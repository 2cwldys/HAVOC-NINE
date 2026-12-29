// How a bot sprints, crouches and lies down: CHANGE 59 (bot_march.h). cl /std:c++17 /EHsc /I ..\src test_bot_march.cpp
#include "bot_march.h"
#include <cstdio>

using namespace march;
static int n, bad;
static void is(bool ok, const char* what) { n++; if (!ok) { bad++; std::printf("FAILED: %s\n", what); } }

static Now walking(float t)
{
	Now q = {};
	q.time = t;
	q.ground = true;
	q.forward = q.full = 330.0f;
	q.to = -1.0f;
	q.dist = 1e6f;
	q.at[0] = t * 260.0f;
	return q;
}

static Now posted(float t)
{
	Now q = walking(t);
	q.forward = 0.0f;
	q.at[0] = 0.0f;
	q.seen = q.halted = q.openLow = q.openLying = q.room = true;
	q.dist = 1200.0f;
	return q;
}

int main()
{
	const float dt = 0.05f;
	State s;
	float t = 100.0f;
	for (int i = 0; i < 80; i++, t += dt)
		step(s, walking(t));
	is(step(s, walking(t)).sprint, "a long way and nobody near: it sprints");
	Now q = walking(t += dt);
	q.spent = 0.9f;
	is(step(s, q).sprint, "as long as its breath lasts");
	q.time = t += dt, q.spent = 0.96f;
	is(!step(s, q).sprint, "then it runs");
	q.time = t += dt, q.spent = 0.5f;
	is(!step(s, q).sprint, "and waits for most of it to come back");
	q.time = t += dt, q.spent = 0.2f;
	is(step(s, q).sprint, "before the next");
	q.time = t += dt, q.to = 200.0f;
	is(!step(s, q).sprint, "not the last steps");
	q.time = t += dt, q.to = 2000.0f, q.side = 300.0f;
	is(!step(s, q).sprint, "nor sideways");
	q = walking(t += dt), q.hit = true;
	is(!step(s, q).sprint, "nor under fire");
	q = walking(t += 1.0f);
	is(!step(s, q).sprint, "nor just after");
	for (int i = 0; i < 40; i++, t += dt)
		step(s, walking(t));
	is(step(s, walking(t)).sprint, "but again when it is quiet");

	// it halts to fire on the way
	q = posted(t += dt);
	q.at[0] = t * 260.0f;
	Do d = step(s, q);
	is(d.crouch && !d.down && !d.sprint, "on its way it crouches to fire and does not lie down");
	q.time = t += dt, q.dist = 500.0f;
	is(!step(s, q).crouch, "near him it stays on its feet");
	q.time = t += dt, q.dist = 1200.0f, q.openLow = false;
	is(!step(s, q).crouch, "and where he is not to be seen from below");

	// posted
	t += 100.0f;
	for (int i = 0; i < 100; i++, t += dt)
	{
		q = posted(t);
		q.seen = q.halted = false;
		step(s, q);
	}
	q = posted(t);
	q.room = false;
	is(!step(s, q).down, "in a doorway or among its own it does not lie down");
	q = posted(t += dt), q.openLying = false;
	is(!step(s, q).down, "nor behind something");
	d = step(s, posted(t += dt));
	is(d.down && !d.crouch, "posted, a far enemy: it lies down");
	is(!step(s, posted(t += dt)).down, "one press");
	int ups = 0;
	for (int i = 0; i < 100; i++, t += dt)
	{
		q = posted(t);
		q.lies = true;
		ups += step(s, q).up;
	}
	is(ups == 0, "and stays while there is somebody to fire at");
	float quiet = t;
	for (; t < quiet + 20.0f; t += dt)
	{
		q = posted(t);
		q.lies = true, q.seen = q.halted = false;
		if (step(s, q).up)
			break;
	}
	is(std::fabs(t - quiet - LIE_QUIET) < 0.2f, "four seconds after the last it gets up");
	is(!step(s, q).up, "with one press");
	quiet = t += 2.0f;
	for (; t < quiet + 20.0f; t += dt)
	{
		q = posted(t);
		q.lies = true, q.halted = false, q.forward = 330.0f;
		if (step(s, q).up)
			break;
	}
	is(t - quiet < 1.0f, "an order to go gets it up at once, enemy or not: no attack stops for it");
	quiet = t += 2.0f;
	for (; t < quiet + 20.0f; t += dt)
	{
		q = posted(t);
		q.lies = true, q.openLying = false;
		if (step(s, q).up)
			break;
	}
	is(t - quiet < 1.6f, "and an enemy it cannot see from down there");
	std::printf("%d checks, %d failed\n", n, bad);
	return bad != 0;
}
