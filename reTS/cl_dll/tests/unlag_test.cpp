// Where a soldier or a vehicle was a moment ago (common/h9_unlag.h), without the engine.
#include "../../common/h9_unlag.h"

#include <stdio.h>

using namespace h9unlag;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}
static bool Is(float a, float b, float e = 0.6f) { return fabsf(a - b) <= e; }

int main()
{
	float o[3] = {}, a[3] = {}, p[3], q[3];
	{
		Track r;
		Expect(!At(r, 5, false, p, q), "no track, no place");
		// a vehicle at 500 a second, 60 frames a second, turning through north
		for (int i = 0; i <= 300; i++)
		{
			const float t = 10 + i / 60.0f;
			o[0] = 500 * (t - 10), a[1] = 200 + 40 * (t - 10);
			a[1] -= 360 * floorf(a[1] / 360);
			Record(r, t, t, o, a);
		}
		for (float back = 0; back < 0.6f; back += 0.013f)
		{
			Expect(At(r, 15 - back, false, p, q) && Is(p[0], 500 * (5 - back), 1), "a vehicle's place at any time of the last 0.6 s");
			Expect(Is(Turn(0, q[1] - 200 - 40 * (5 - back), 1), 0), "and the way it faces, through north too");
		}
		Expect(At(r, 99, false, p, q) && Is(p[0], 2500), "after the last word: the last place");
		Expect(At(r, 1, false, p, q) && p[0] > 1900, "before the first that is kept: the first");
		Record(r, 1, 1, o, a);
		Expect(r.n == 1, "a clock begun anew forgets");
	}
	{
		// 200 frames a second still leave half a second
		Track r;
		for (int i = 0; i <= 1000; i++)
			o[0] = i * 1.0f, Record(r, 10 + i * 0.005f, 10 + i * 0.005f, o, a);
		Expect(At(r, 14.5f, false, p, q) && Is(p[0], 900, 1.5f), "at 200 frames a second as well");
	}
	{
		// a soldier stands, then steps 25 units ten times a second; seen at 60 frames a second
		Track r;
		for (int i = 0; i <= 240; i++)
		{
			const float t = 10 + i / 60.0f;
			o[0] = 25.0f * (t < 12 ? 0 : (int)((t - 12) * 10 + 1.001f)), a[0] = a[1] = a[2] = 0;
			Record(r, t, t, o, a);
		}
		Expect(At(r, 11.8f, false, p, q) && Is(p[0], 0), "he stood");
		Expect(At(r, 11.95f, false, p, q) && Is(p[0], 12.5f, 5), "the first step is gone in a tenth of a second, not in the whole wait");
		Expect(At(r, 13.05f, false, p, q) && Is(p[0], 25 * 11.5f, 5), "between two steps he is drawn between them");
		Expect(At(r, 13.05f, true, p, q) && Is(p[0], 25 * 11.0f), "or where the last one put him");
	}
	{
		Track r;
		for (int i = 0; i < 20; i++)
			o[0] = i < 10 ? 0.1f * i : 3000 + 0.1f * i, Record(r, 10 + i * 0.05f, 10 + i * 0.05f, o, a);
		for (float t = 10; t < 11; t += 0.007f)
			Expect(At(r, t, false, p, q) && (p[0] < 2 || p[0] > 2999), "who was put somewhere is never between");
	}
	{
		// a step counts from the moment it was made, not from the frame it is seen in
		Track r;
		o[0] = 0;
		Record(r, 10, 10, o, a);
		for (int i = 1; i < 30; i++)
			o[0] = 25.0f * i, Record(r, 10 + i * 0.1f, 10 + i * 0.1f - 0.02f, o, a);
		Expect(At(r, 11.98f, false, p, q) && Is(p[0], 500), "the time it was made");
		Record(r, 13, 9, o, a);
		o[0] = 800;
		Record(r, 13.1f, 9, o, a);
		Expect(At(r, 13.1f, false, p, q) && Is(p[0], 800), "a time before the last key is not believed");
	}
	float ago = -1;
	for (float clock = 0.3f; clock < 5000; clock = clock * 1.37f + 0.111f)
		for (float back = 0; back < 0.29f; back += 0.07f)
			Expect(Ago(ToCmd(clock - back), clock, 0.5f, ago) && Is(ago, back, 0.0021f), "the moment of his picture comes back from the command");
	Expect(!Ago(0, 100, 0.5f, ago) && !Ago(3, 100, 0.5f, ago) && !Ago(-4001, 100, 0.5f, ago), "nothing said, or nonsense");
	Expect(Ago(ToCmd(98), 100, 0.5f, ago) && ago == 0.5f, "never past the cap");
	Expect(Ago(ToCmd(100.02f), 100, 0.5f, ago) && ago == 0, "a clock a little ahead: now");
	Expect(ToCmd(3.9999f) <= -1 && ToCmd(3.999f) == -4000 && ToCmd(4) == -1, "it fits the command's field (16 bits in eighths)");
	Expect(Late(GLIDES, 0) == 0.1f && Late(STANDS, 0.1f) == 0 && Late(PLAYER, 0.05f) == 0.05f && Late(PLAYER, 9) == 0.1f && Late(PLAYER, -1) == 0 && Late(VEHICLE, 0.05f) == 0.05f && Late(VEHICLE, 0.01f) == 0.03f && Late(VEHICLE, 1) == 0.1f, "how each is drawn");
	const float src[3] = {0, 0, 0}, dir[3] = {1, 0, 0}, on[3] = {500, 30, 0}, off[3] = {500, 90, 0}, behind[3] = {-90, 0, 0}, past[3] = {1090, 0, 0};
	Expect(Near(src, dir, 1000, on, 40) && !Near(src, dir, 1000, off, 40) && !Near(src, dir, 1000, behind, 40) && !Near(src, dir, 1000, past, 40), "only what the round passes");
	printf("unlag_test: %d checks, %d bad\n", s_checks, s_bad);
	return s_bad != 0;
}
