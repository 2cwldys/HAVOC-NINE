// How Strategy's infantry moves (common/h9_soldier.h), without the engine.
#include "../../common/h9_soldier.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace h9move;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}
static bool Near(float a, float b, float by = 0.011f) { return fabsf(a - b) <= by; }

int main()
{
	// ---- how it travels
	Tune t;
	t.on = true, t.run = 260, t.sprint = 365, t.tire = 7, t.rest = 8.5f, t.crawl = 60, t.pause = 1.2f, t.crouched = 0.75f, t.lying = 0.55f;
	char key[128];
	Write(t, key, sizeof(key));
	const Tune r = Read(key);
	Expect(r.on && r.run == 260 && r.sprint == 365 && Near(r.tire, 7) && Near(r.rest, 8.5f) && r.crawl == 60 && Near(r.pause, 1.2f) && Near(r.crouched, 0.75f) && Near(r.lying, 0.55f), "the numbers come over as they were sent");
	Tune wild;
	wild.on = true, wild.run = 1e6f, wild.sprint = 1e6f, wild.tire = 1e6f, wild.rest = 1e6f, wild.crawl = 1e6f, wild.pause = 1e6f, wild.crouched = 1e6f, wild.lying = 1e6f;
	Write(wild, key, sizeof(key));
	Expect(strlen(key) < 48, "the longest key is short");
	Expect(Read(key).pause < 8, "and its clock fits what travels in fuser3");
	Expect(!Read(nullptr).on && !Read("").on && !Read("0").on && !Read("x").on, "no key, or 0: TS's movement");
	Expect(Read("1").on && !Read("1").OnFoot(), "1: no stunts, and speeds as they were (a Mech)");
	Tune mech;
	mech.on = true;
	Write(mech, key, sizeof(key));
	Expect(!strcmp(key, "1"), "which is what is written for one");
	Expect(!Read("260/365").OnFoot(), "half a key moves nobody");
	Expect((SPRINT & LYING) == 0 && (SPRINT & STAGGER) == 0, "the bits do not share");

	// ---- the sprint
	const Keys on = {true, false, 400, 0, false, false};
	Expect(Sprints(t, on, false, 0), "the key and forward: he sprints");
	Keys k = on;
	k.run = false; Expect(!Sprints(t, k, true, 0), "not without the key"); k = on;
	k.hands = true; Expect(!Sprints(t, k, true, 0), "nor with a finger on the gun"); k = on;
	k.forward = 0, k.side = 400; Expect(!Sprints(t, k, true, 0), "nor sideways"); k = on;
	k.forward = -400; Expect(!Sprints(t, k, true, 0), "nor backwards"); k = on;
	k.side = 400; Expect(Sprints(t, k, true, 0), "but aslant"); k = on;
	k.low = true; Expect(!Sprints(t, k, true, 0), "nor crouched or lying"); k = on;
	k.held = true; Expect(!Sprints(t, k, true, 0), "nor in the water or on a ladder");
	Tune none = t;
	none.tire = 0; Expect(!Sprints(none, on, false, 0), "a breath of 0 seconds: no sprint");
	none = mech; Expect(!Sprints(none, on, false, 0), "a Mech does not");
	const float frames[] = {0.005f, 0.01f, 0.033f};
	for (float dt : frames)
	{
		float spent = 0, ran = 0, back = 0;
		bool s = false;
		while (ran < 30 && (s = Sprints(t, on, s, spent)))
			spent = Breath(t, spent, true, dt), ran += dt;
		Expect(Near(ran, t.tire, 0.05f), "a full breath lasts its seconds at any frame rate");
		Expect(!Sprints(t, on, false, spent), "out of it, the key held does nothing");
		while (back < 30 && !(s = Sprints(t, on, false, spent)))
			spent = Breath(t, spent, false, dt), back += dt;
		Expect(Near(back, t.rest * kFresh, 0.05f), "until a fifth of it is back: no stutter");
		while (back < 30 && spent > 0)
			spent = Breath(t, spent, false, dt), back += dt;
		Expect(Near(back, t.rest, 0.05f), "and all of it after the rest");
	}
	Expect(Speed(t, false, false, 0) == 260 && Speed(t, true, false, 0) == 365 && Speed(t, false, true, 0) == 60 && Speed(t, false, true, 0.2f) == 0, "his speeds");

	// ---- lying down and getting up
	const float dt = 0.01f;
	const Ask idle = {false, false, true, true, false};
	Ask press = idle;
	press.key = true;
	Lie l;
	Ask no = press;
	no.ground = false; Expect(Step(t, l, no, dt) == NOTHING, "not in the air"); no = press;
	no.can = false; Expect(Step(t, l, no, dt) == NOTHING, "nor on a ladder or in the water");
	Expect(Step(mech, l, press, dt) == NOTHING, "nor a Mech");
	Expect(Step(t, l, press, dt) == DOWN && l.lying, "the key lays him down");
	Expect(HandsBusy(t, LYING, l.clock), "on the way down he cannot fire");
	Expect(Step(t, l, press, dt) == NOTHING && l.lying, "nor turn round on the way");
	float down = 0;
	while (l.clock > 0 && down < 5)
		Step(t, l, idle, dt), down += dt;
	Expect(Near(down, kDown, 0.03f) && l.lying && !HandsBusy(t, LYING, l.clock), "down, he can");
	for (int i = 0; i < 3000; i++)
		Expect(Step(t, l, idle, dt) == NOTHING, "he stays until he says otherwise");
	Ask up = idle;
	up.up = true;
	Expect(Step(t, l, up, dt) == UP && !l.lying && GettingUp(t, false, l.clock) && HandsBusy(t, 0, l.clock), "jump or crouch gets him up, and that takes him a moment");
	float rise = 0, wait = 0;
	while (GettingUp(t, false, l.clock) && rise < 5)
		Step(t, l, press, dt), rise += dt, wait += dt;
	Expect(Near(rise, kUp, 0.03f) && !l.lying, "in which he cannot lie down");
	while (!l.lying && wait < 10)
		Step(t, l, press, dt), wait += dt;
	Expect(Near(wait, t.pause, 0.04f), "nor until the pause is over");
	Ask wet = idle;
	wet.can = false;
	Expect(Step(t, l, wet, dt) == UP, "water gets him up at once");
	// what crosses the net is cut to a whole number: both sides must still say the same after every command, at any length of command
	for (int ms = 1; ms <= 50; ms++)
	{
		float server = Wire(PauseOf(t));
		int apart = 0;
		while (server > 0)
		{
			const float client = (int)(server * 1000) * 0.001f;
			apart += GettingUp(t, false, server) != GettingUp(t, false, client) || Wire(Grid(server - ms * 0.001f)) != Wire(Grid(client - ms * 0.001f));
			server = Wire(Grid(Grid(server) - ms * 0.001f));
		}
		Expect(apart == 0, "the clock is the same on both sides");
	}
	l.lying = true, l.clock = 0;
	Ask fall = idle;
	fall.ground = false, fall.falls = true;
	Expect(Step(t, l, fall, dt) == UP, "and a fall");
	Tune hasty = t;
	hasty.pause = 0;
	Expect(PauseOf(hasty) > kUp, "no pause at all is still longer than getting up");

	// ---- the gun
	Expect(HandsBusy(t, SPRINT, 0) && !HandsBusy(t, 0, 0) && !HandsBusy(mech, SPRINT, 1), "a sprint takes his hands, only on foot");
	const float st = Steady(t, false, 0, 0), cr = Steady(t, true, 0, 0), ly = Steady(t, true, LYING, 0);
	Expect(st == 1 && cr < st && ly < cr && Near(cr, 0.75f) && Near(ly, 0.55f), "crouched steadier than standing, lying steadiest");
	Expect(Steady(mech, true, LYING, 0) == 1, "with TS's movement the stance is TS's affair");
	float was = 0;
	for (float s = 0; s <= 400; s += 5)
	{
		const float x = Steady(t, true, LYING, s);
		Expect(x >= was && x <= 1, "faster is never steadier");
		was = x;
	}
	Expect(was == 1, "and at a run there is nothing of it left");

	printf("%d checks, %d failed\n", s_checks, s_bad);
	return s_bad ? 1 : 0;
}
