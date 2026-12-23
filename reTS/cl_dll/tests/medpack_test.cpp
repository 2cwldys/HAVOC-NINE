// ---- H9 Strategy: the medpack's heal effects, the rules alone (h9_medpack_calc.h), with no engine --------------------------------
//   cmake --build <dir> --target medpack_test --config Release, then run medpack_test
#include "../h9_medpack_calc.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace H9Medpack;

static int s_fail = 0, s_pass = 0;
#define CHECK(c)                                                \
	do                                                          \
	{                                                           \
		if (c)                                                  \
			s_pass++;                                           \
		else                                                    \
		{                                                       \
			s_fail++;                                           \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
		}                                                       \
	} while (0)

static bool Near(float a, float b, float eps = 0.01f)
{
	return fabsf(a - b) <= eps;
}

static void TestChannels()
{
	Channels ch;
	CHECK(!ch.Start(0, 3, 1.0f, 1.5f)); // no medic
	CHECK(!ch.Start(2, 0, 1.0f, 1.5f)); // no patient
	CHECK(ch.Start(2, 3, 1.0f, 1.5f));
	CHECK(ch.Expire(1.0f) == 1);
	const Channel* c = ch.Of(3);
	CHECK(c != nullptr && c->medic == 2 && c->patient == 3 && Near(c->end, 2.5f));
	CHECK(ch.Of(2) == c); // found by the medic too
	CHECK(ch.Of(4) == nullptr);
	// a second START from the same medic replaces his channel, it does not take a second slot
	CHECK(ch.Start(2, 5, 1.2f, 1.5f));
	CHECK(ch.Expire(1.2f) == 1);
	CHECK(ch.Of(3) == nullptr && ch.Of(5) != nullptr);
	// another medic on the same patient: two channels
	CHECK(ch.Start(7, 5, 1.3f, 1.5f));
	CHECK(ch.Expire(1.3f) == 2);
	// a STOP ends his alone
	CHECK(ch.End(2));
	CHECK(!ch.End(2));
	CHECK(ch.Expire(1.4f) == 1);
	// a lost DONE: the channel outlives its end by the grace, then goes
	CHECK(ch.Expire(1.3f + 1.5f + kChannelGrace - 0.01f) == 1);
	CHECK(ch.Expire(1.3f + 1.5f + kChannelGrace + 0.01f) == 0);
	// full: a medic with no slot is refused, one who has a slot is not
	ch.Clear();
	for (int i = 0; i < kMaxChannels; i++)
		CHECK(ch.Start(10 + i, 1, 0.0f, 1.0f));
	CHECK(!ch.Start(99, 1, 0.0f, 1.0f));
	CHECK(ch.Start(10, 2, 0.0f, 1.0f));
	// a negative length is no length
	ch.Clear();
	CHECK(ch.Start(2, 3, 5.0f, -1.0f));
	CHECK(Near(ch.Of(2)->end, 5.0f));
}

static void TestProgress()
{
	Channel c;
	c.start = 10.0f;
	c.end = 11.5f;
	CHECK(Near(Progress(c, 9.0f), 0.0f));
	CHECK(Near(Progress(c, 10.75f), 0.5f));
	CHECK(Near(Progress(c, 12.0f), 1.0f));
	c.end = c.start; // no length: done
	CHECK(Near(Progress(c, 10.0f), 1.0f));
}

static void TestBeam()
{
	const float a[3] = {0, 0, 0}, b[3] = {100, 0, 20};
	float p[3];
	BeamPoint(a, b, 0.0f, p);
	CHECK(Near(p[0], 0) && Near(p[1], 0) && Near(p[2], 0));
	BeamPoint(a, b, 1.0f, p);
	CHECK(Near(p[0], 100) && Near(p[2], 20, 0.02f));
	BeamPoint(a, b, 0.5f, p);
	CHECK(Near(p[0], 50) && Near(p[2], 10 + kArc)); // lifted by the arc in its middle
}

static void TestFlash()
{
	CHECK(FlashAlpha(-0.1f) == 0);
	CHECK(FlashAlpha(0.0f) == 0);
	CHECK(FlashAlpha(kFlashRise) == kFlashAlpha); // its strongest
	CHECK(FlashAlpha(0.04f) > 0 && FlashAlpha(0.04f) < kFlashAlpha);
	CHECK(FlashAlpha(0.4f) > 0 && FlashAlpha(0.4f) < kFlashAlpha);
	CHECK(FlashAlpha(kFlashLife) == 0);
	CHECK(FlashAlpha(100.0f) == 0); // the "never healed" start time
	// it only falls after its peak
	int last = kFlashAlpha + 1;
	bool falls = true;
	for (float t = kFlashRise; t < kFlashLife; t += 0.02f)
	{
		const int a = FlashAlpha(t);
		falls = falls && a <= last;
		last = a;
	}
	CHECK(falls);
}

static void TestNumber()
{
	float rise = -1, bright = -1;
	CHECK(!Number(-0.1f, rise, bright));
	CHECK(Number(0.0f, rise, bright) && Near(rise, 0) && Near(bright, 1));
	CHECK(Number(kNumberLife * 0.5f, rise, bright) && rise > kNumberRise * 0.5f && Near(bright, 1)); // eases out: past half way
	CHECK(Number(kNumberLife * 0.8f, rise, bright) && Near(bright, 0.5f));
	CHECK(!Number(kNumberLife, rise, bright));
	char t[16];
	CHECK(NumberText(25, t, sizeof(t)) && strcmp(t, "+25 HP") == 0);
	CHECK(!NumberText(0, t, sizeof(t)));
	CHECK(!NumberText(-5, t, sizeof(t)));
	CHECK(!NumberText(25, t, 4)); // too short to hold it
}

static void TestMotes()
{
	float carry = 0.0f;
	int n = 0;
	for (int i = 0; i < 100; i++)
		n += MotesDue(0.01f, carry); // one second at 100 frames
	CHECK(n == (int)kMoteRate || n == (int)kMoteRate - 1);
	carry = 0.0f;
	CHECK(MotesDue(0.0f, carry) == 0);
	CHECK(MotesDue(-1.0f, carry) == 0);
	CHECK(MotesDue(5.0f, carry) == (int)(0.25f * kMoteRate)); // a stalled frame does not burst
}

static void TestStatus()
{
	CHECK(Bars(4, 4) == 4 && Bars(3, 4) == 3 && Bars(2, 4) == 2 && Bars(1, 4) == 1 && Bars(0, 4) == 0);
	CHECK(Bars(1, 8) == 1);  // one left of eight: a bar, never an empty screen
	CHECK(Bars(5, 8) == 3);  // rounded up
	CHECK(Bars(9, 8) == 4);  // more than the most: full
	CHECK(Bars(3, 0) == 0 && Bars(-1, 4) == 0);
	Status s;
	CHECK(StatusModel(s, 0.0f) == 4); // nothing heard: full and ready
	const unsigned char m1[3] = {2, 4, 40};
	CHECK(ReadStatus(m1, 3, 10.0f, s));
	CHECK(StatusModel(s, 10.0f) == 7);  // two bars, cooling 4 s
	CHECK(StatusModel(s, 13.9f) == 7);
	CHECK(StatusModel(s, 14.01f) == 2); // the cooldown over
	const unsigned char m2[3] = {0, 4, 0};
	CHECK(ReadStatus(m2, 3, 20.0f, s) && StatusModel(s, 20.0f) == 0); // empty
	CHECK(!ReadStatus(m2, 2, 20.0f, s) && !ReadStatus(nullptr, 3, 20.0f, s));
	CHECK(StatusModel(s, 20.0f) == 0); // a bad message changed nothing
	for (int k = 0; k < 10; k++)
		CHECK(StatusModel(Status{true, k % 5, 4, k >= 5 ? 1e9f : 0.0f}, 1.0f) == (k % 5) + (k >= 5 ? 5 : 0));
	// the body number: the donor's glock has studio 1, silencer 2, light 2, main 1, glow 1, then status 10 at base 4
	CHECK(BodyWith(0, 4, 10, 7) == 28);
	CHECK(BodyWith(28, 4, 10, 2) == 8);
	CHECK(BodyWith(3, 4, 10, 2) == 11);   // the silencer and light bits (1, 2) kept
	CHECK(BodyWith(3 + 40, 4, 10, 0) == 43); // and a later bodypart's (base 40)
	CHECK(BodyWith(0, 4, 10, 99) == 36);  // past the last: the last
	CHECK(BodyWith(5, 0, 10, 3) == 5);    // no such bodypart: as it was
}

int main()
{
	TestStatus();
	TestChannels();
	TestProgress();
	TestBeam();
	TestFlash();
	TestNumber();
	TestMotes();
	printf("medpack_test: %d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
