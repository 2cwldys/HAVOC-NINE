// A blow that waits for the one it is meant for (common/h9_meleelag.h): whole exchanges between two people with a ping, command by command.
//   g++ -std=c++17 -I.. -I../../common meleelag_test.cpp && ./a.out
#include <stdio.h>
#include "../../common/h9_meleelag.h"

using namespace h9meleelag;

static int s_checks, s_failed;
#define CHECK(x) do { s_checks++; if (!(x)) { s_failed++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

const float MOST = 0.3f;

struct Outcome
{
	bool stopped;
	float waited; // seconds from the landing until it was settled
	float age;    // of the guard as the blow got to him
};

// A blow lands at `landed`. He, `ping` seconds round, raises his guard when his picture shows the moment `raises`, and sends a command every hundredth.
static Outcome Play(float landed, float ping, float raises)
{
	Outcome o = {false, 0, 0};
	for (int i = 0; i < 2000; i++)
	{
		const float now = landed - 1.0f + i * 0.01f + 0.003f; // the server's clock as this command comes
		const float picture = now - ping;
		const bool up = picture >= raises;
		const float t = picture - raises;
		if (now < landed)
			continue; // not there yet
		if (now - 0.01f < landed && up) // the server knew of it as the blow landed
		{
			float lead = 0;
			CHECK(Lead(h9unlag::ToCmd(picture), landed, lead));
			o.stopped = true;
			o.age = GuardAge(t, lead);
			return o;
		}
		float lead = 0;
		CHECK(Lead(h9unlag::ToCmd(picture), landed, lead));
		CHECK(fabsf(lead - (landed - picture)) < 0.0021f);
		const Verdict v = Judge(lead, now - landed, MOST);
		if (v == MAY_STOP && up)
		{
			o.stopped = true;
			o.waited = now - landed;
			o.age = GuardAge(t, lead);
			return o;
		}
		if (v == LANDS)
		{
			o.waited = now - landed;
			return o;
		}
	}
	CHECK(false);
	return o;
}

int main()
{
	const float pings[] = {0.0f, 0.005f, 0.03f, 0.08f, 0.15f, 0.25f};
	const float starts[] = {2.0f, 3.99f, 7.999f, 100.0f, 1999.5f, 5000.0f}; // round the four seconds' turn too
	for (float landed : starts)
		for (float ping : pings)
		{
			// up in his picture before the blow: stopped, whatever the ping; up after it: struck
			for (float before = 0.02f; before < 0.6f; before += 0.05f)
			{
				const Outcome o = Play(landed, ping, landed - before);
				CHECK(o.stopped);
				CHECK(o.waited <= ping + 0.02f);
				CHECK(fabsf(o.age - before) < 0.016f); // just in time or not: by his own picture, the ping makes no guard younger
			}
			for (float after = 0.02f; after < 0.6f; after += 0.05f)
			{
				const Outcome o = Play(landed, ping, landed + after);
				CHECK(!o.stopped);
				CHECK(o.waited <= ping + 0.02f); // and it waits no longer than his picture takes
			}
		}
	// beyond the most it waits, what he did comes too late
	CHECK(!Play(10.0f, 0.5f, 9.9f).stopped);
	CHECK(Play(10.0f, 0.5f, 9.9f).waited < MOST + 0.02f);
	CHECK(Play(10.0f, 0.5f, 9.5f).stopped);

	float lead = 7;
	CHECK(!Lead(0, 5, lead) && !Lead(3, 5, lead) && !Lead(-5000, 5, lead)); // nothing said, a pilot's look, no moment at all
	CHECK(fabsf(LeadByPing(10.0f, 9.9f, 0.15f) - 0.1f) < 0.001f);
	CHECK(GuardAge(0.1f, 0.15f) == 0.25f && GuardAge(0.1f, -0.2f) == 0.1f);
	printf("%d checks, %d failed\n", s_checks, s_failed);
	return s_failed != 0;
}
