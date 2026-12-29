// Gunfire from far away (h9_farfire_calc.h), without the engine: how loud a gun is at every distance with its own sound and the layer.
#include "h9_farfire_calc.h"

#include <stdio.h>

using namespace h9far;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}
static float Db(float v) { return v > 0.00001f ? 20 * log10f(v) : -100; }

int main()
{
	// name, layer, where the near sound ends, the near and the far file's loudness (LUFS over the loudest 400 ms)
	static const struct { const char* name; int c; float end, nearDb, farDb; } g[] = {
		{"rifle", RIFLE, NEAR_GUN, -8, -15}, {"machine gun", HEAVY, NEAR_GUN, -7, -14}, {"vehicle MG", HEAVY, 1250, -11, -14},
		{"tank cannon", CANNON, 3570, -9, -13}, {"howitzer", CANNON, 6250, -8.5f, -13}, {"explosion", BLAST, 1000 / BLAST_ATTN, -8, -13}};
	static const float at[] = {0, 250, 500, 1000, 1250, 1500, 2500, 4000, 6000, 9000};
	printf("LUFS at     ");
	for (float d : at)
		printf("%7.0f", d);
	printf("\n");
	for (const auto& s : g)
	{
		auto level = [&](float d) {
			const float n = 1 - d / s.end, near_ = n > 0 ? n * powf(10, s.nearDb / 20) : 0, far_ = Volume(s.c, s.end, d) * powf(10, s.farDb / 20);
			return Db(sqrtf(near_ * near_ + far_ * far_));
		};
		printf("%-12s", s.name);
		for (float d : at)
			printf("%7.1f", level(d));
		printf("\n");
		Expect(Volume(s.c, s.end, s.end * 0.39f) == 0, "up close there is only the gun itself");
		Expect(level(1500) > -45, "at 1500 units it is heard");
		if (s.c != RIFLE && s.c != HEAVY)
			Expect(level(4000) > -40, "a cannon and a blast carry across the map");
		for (float d = 0; d < 5000; d += 100)
		{
			Expect(level(d + 100) < level(d) + 1.5f, "further is not louder");
			if (level(d + 100) > -50)
				Expect(level(d) - level(d + 100) < 5, "and there is no hole between the two");
		}
		Expect(Volume(s.c, s.end, LayerOf(s.c).range + 1) == 0, "it ends");
	}
	Expect(fabsf(Delay(1350) - 0.1f) < 0.001f && Delay(0) == 0, "it comes late");
	Expect(Pitch(RIFLE, 0, 1, 0) == 100 && Pitch(RIFLE, 6000, 1, 0) == 86 && Pitch(RIFLE, 1000, 0.2f, 0) < 50 && Pitch(BLAST, 0, 0, -90) >= 20, "and lower");
	int c;
	float r;
	Expect(OfVehicle(0, c, r) && c == HEAVY && OfVehicle(3, c, r) && c == CANNON && !OfVehicle(5, c, r) && !OfVehicle(-1, c, r), "the vehicles' guns");

	Voices v;
	Expect(v.Take(3, 0.3f, 1, 1) == 0 && v.Take(3, 0.3f, 1.1f, 1) == 1 && v.Take(3, 0.3f, 1.2f, 1) == 0 && v.Take(3, 0.3f, 1.3f, 1) == 1, "a shooter's shots take turns on two channels");
	int used = 0;
	for (const Voice& a : v.v)
		used += a.until > 1.3f;
	Expect(used == 2, "and no more");
	for (int e = 4; e < 4 + VOICES - 2; e++)
		Expect(v.Take(e, 0.2f, 1.4f, 5) == 0, "room for the others");
	Expect(v.Take(90, 0.1f, 1.5f, 1) < 0, "a quieter one finds no room");
	Expect(v.Take(91, 0.25f, 1.5f, 1) == 0, "a louder one takes the quietest's");
	Expect(v.Take(4, 0.2f, 1.5f, 1) >= 0 || v.Take(5, 0.2f, 1.5f, 1) >= 0, "one who plays already keeps his");
	Expect(v.Take(92, 0.1f, 9, 1) == 0, "they end");
	v.Take(92, 0.1f, 500, 1);
	Expect(v.Take(93, 0.1f, 2, 1) == 0, "a clock that began again");
	v.Clear();
	for (int i = 0; i < VOICES; i++)
		Expect(v.Take(0, 0.5f, 1, 3) == 0, "blasts have a voice each");
	Expect(v.Take(0, 0.5f, 1, 3) < 0, "up to the limit");
	printf("%d checks, %d failed\n", s_checks, s_bad);
	return s_bad ? 1 : 0;
}
