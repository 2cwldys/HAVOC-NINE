// The parachute's rules and movement (pm_shared/h9_parachute.h), without the engine.
#include "../../pm_shared/h9_parachute.h"

#include <stdio.h>

using namespace h9para;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}

struct Sim // a man falling over flat ground at 0
{
	Chute c;
	Now n = {};
	float z = 0, vel[3] = {0, 0, 0}, height = 400, speed = 200;
	int key = 0;
	bool open = false;
	void Run(float seconds, bool space, float wishX = 0, float dt = 0.01f)
	{
		const float end = n.time + seconds;
		while (n.time < end)
		{
			n.time += dt;
			n.space = space;
			n.air = z > 0;
			n.high = z >= height;
			n.down = -vel[2];
			key = KeyValue(c.Step(n), speed);
			open = n.air && IsOpen(key, space);
			const float wish[2] = {wishX, 0};
			if (open)
				ParaMove(vel, wish, (float)key, 800, dt);
			else if (n.air)
				vel[2] -= 800 * dt;
			z += vel[2] * dt;
			if (z <= 0)
				z = 0, vel[2] = 0;
		}
	}
};

static Sim Falling(float z)
{
	Sim s;
	s.n.can = true, s.n.time = 10, s.z = z;
	return s;
}

int main()
{
	{
		Sim s = Falling(3000);
		s.Run(1, false);
		Expect(!s.open && s.key == 200, "falling, no key: it may, it is not open");
		const float fast = -s.vel[2];
		s.Run(0.4f, true);
		Expect(s.open && fast > 700 && -s.vel[2] < 230 && -s.vel[2] >= 200, "braked over about 0.4 seconds");
		s.Run(1, true, 1);
		Expect(fabsf(-s.vel[2] - 200) < 2 && s.vel[0] > 200 && s.vel[0] <= 250, "it falls at its speed and is steered");
		s.Run(0.3f, false);
		Expect(!s.open && s.key == 0 && -s.vel[2] > 400, "let go: it closes and he falls");
		s.Run(0.5f, true);
		Expect(!s.open, "not again at once");
		s.Run(0.6f, true);
		Expect(s.open, "again after a second, still high enough");
		s.Run(20, true);
		Expect(s.z == 0 && !s.open && s.key == 0, "landed: closed");
	}
	{
		Sim s = Falling(3000);
		s.Run(1.5f, true);
		Expect(!s.open, "space held since before the fall: it must be pressed anew");
		s.Run(0.05f, false), s.Run(0.05f, true);
		Expect(s.open, "pressed anew: open");
	}
	{
		Sim s = Falling(390);
		for (int i = 0; i < 100; i++)
		{
			s.Run(0.02f, i % 2 != 0);
			Expect(s.key == 0, "under the height nothing changes");
		}
	}
	{
		Sim s = Falling(700);
		s.Run(0.3f, false), s.Run(0.2f, true);
		Expect(s.open, "opened over the height");
		while (s.z > 100)
			s.Run(0.05f, true);
		Expect(s.open && -s.vel[2] < 230, "it stays open under the height");
	}
	{
		Sim s = Falling(3000);
		s.n.seated = true, s.Run(1, false);
		Expect(s.key == 0, "not in a seat");
		s.vel[2] = -300, s.n.seated = false, s.Run(0.3f, false);
		Expect(s.key == 0, "not at once after getting out");
		s.Run(0.2f, false);
		Expect(s.key == 200, "after 0.4 seconds");
		Sim t = Falling(3000);
		t.n.seated = true, t.Run(1, true), t.vel[2] = -100;
		t.n.seated = false, t.Run(1, true);
		Expect(!t.open, "space held when he left the seat does not open it");
	}
	{
		Sim s = Falling(3000);
		s.n.bot = true, s.Run(1, false);
		Expect(s.open && s.key == -200, "a bot opens it by himself");
		s.Run(20, false);
		Expect(s.z == 0 && s.key == 0, "and lands");
	}
	{
		Sim s = Falling(3000);
		s.Run(0.5f, false), s.Run(0.3f, true), s.n.can = false, s.Run(0.02f, true);
		Expect(!s.open && s.key == 0, "dead or switched off: closed");
	}
	{
		float a[3] = {0, 0, -900}, b[3] = {0, 0, -900};
		const float w[2] = {1, 0};
		for (int i = 0; i < 100; i++)
			ParaMove(a, w, 200, 800, 0.01f);
		for (int i = 0; i < 25; i++)
			ParaMove(b, w, 200, 800, 0.04f);
		Expect(fabsf(a[2] - b[2]) < 3 && fabsf(a[0] - b[0]) < 3, "the same at 25 and 100 frames a second");
		float up[3] = {0, 0, 100};
		ParaMove(up, w, 200, 800, 0.01f);
		Expect(up[2] < 100 && up[2] > 80, "going up he slows as ever");
	}
	Expect(KeyValue(1, 5) == 20 && KeyValue(1, 5000) == 1000 && KeyValue(0, 200) == 0 && KeyValue(-1, 200) == -200, "the key's bounds");
	Expect(!IsOpen(0, true) && !IsOpen(200, false) && IsOpen(-200, false), "who opens it");
	printf("%s: %d checks, %d failed\n", s_bad ? "FAIL" : "PASS", s_checks, s_bad);
	return s_bad ? 1 : 0;
}
