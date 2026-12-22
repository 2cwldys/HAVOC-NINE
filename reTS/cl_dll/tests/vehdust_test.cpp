// The dust behind a driving vehicle, without the game (h9_vehdust_calc.h).
//   cl /std:c++17 /EHsc /I.. vehdust_test.cpp && vehdust_test.exe [<a map .bsp>]
#include "h9_vehdust_calc.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace h9dust;
static int s_n = 0, s_bad = 0;
#define CHECK(c) (s_n++, (c) ? 0 : (s_bad++, printf("line %d: %s\n", __LINE__, #c)))

int main(int argc, char** argv)
{
	// the ground
	CHECK(GroundOf("st_sand", 'C') == SAND && GroundOf("ST_DUSTGRAV", 'C') == SAND && GroundOf("st_gravel", 'C') == DIRT && GroundOf("st_ash", 'C') == DIRT);
	CHECK(GroundOf("st_conc", 'C') == HARD && GroundOf("st_pad", 'C') == HARD && GroundOf("st_steel", 'M') == HARD && GroundOf("st_oil", 'C') == HARD && GroundOf("st_oildust", 'C') == SAND && GroundOf("st_rock", 'C') == DIRT);
	CHECK(GroundOf("out_field9", 'D') == DIRT && GroundOf("dm_snow1", 'C') == SNOW && GroundOf("!st_toxic", 'S') == HARD && GroundOf(nullptr, 'C') == HARD);
	CHECK(GroundWith(HARD, true, false, false, true) == SNOW && GroundWith(HARD, false, true, false, false) == SAND);
	CHECK(GroundWith(SAND, false, false, false, true) == WET && GroundWith(SAND, false, true, true, true) == PUDDLE && GroundWith(SAND, false, false, false, false) == SAND);
	// the colour: snow white; the texture's hue kept, made light; a black texture falls back
	const Rgb rust = {92, 52, 34}, black = {1, 1, 1};
	const Rgb c = DustColour(DIRT, &rust), s = DustColour(SNOW, &rust), k = DustColour(SAND, &black);
	CHECK(s.r > 230 && s.b >= s.r && c.r > c.g && c.g > c.b && c.r > rust.r && c.r <= 235 && k.r > k.b && k.r > 150);
	CHECK(Lit(0) < 0.15f && Lit(255) == 1.0f && Lit(60) < Lit(120));
	// how much
	CHECK(Lift(0, 0, true) == 0 && Lift(50, 0, true) == 0 && Lift(-300, 0, false) > 0.3f && Lift(900, 0, false) == 1.0f);
	CHECK(Lift(0, 40, true) > 0 && Lift(0, 40, true) < 0.4f && Lift(0, 40, false) == 0 && Lift(500, 40, true) == Lift(500, 0, true));
	Puff tank, buggy, own, away, less;
	CHECK(PuffOf(SAND, 1, 40, 2, 300, false, tank) && PuffOf(SAND, 1, 3, 2, 300, false, buggy) && PuffOf(SAND, 1, 40, 2, 300, true, own));
	CHECK(tank.scale > buggy.scale * 1.5f && tank.alpha > buggy.alpha && tank.alpha <= 0.3f && own.alpha < tank.alpha);
	CHECK(PuffOf(SAND, 1, 40, 2, 4000, false, away) && away.gap > tank.gap * 2 && away.life < tank.life && !PuffOf(SAND, 1, 40, 2, 4300, false, away));
	CHECK(PuffOf(SAND, 1, 40, 1, 300, false, less) && less.gap > tank.gap && less.alpha < tank.alpha);
	CHECK(!PuffOf(SAND, 1, 40, 0, 300, false, less) && !PuffOf(HARD, 1, 40, 2, 300, false, less) && !PuffOf(WET, 1, 40, 2, 300, false, less) && !PuffOf(SAND, 0, 40, 2, 300, false, less));
	Puff snow;
	CHECK(PuffOf(SNOW, 1, 40, 2, 300, false, snow) && snow.alpha <= 0.31f && snow.life > tank.life);
	// ten tanks at full speed stay under the cap by themselves, or are held there
	CHECK(10 * 2 * tank.life / tank.gap > 100 && Room(0) == 1.0f && Room(LIVE_MAX) == 0.0f && Room(LIVE_MAX * 3 / 4) > 1.5f);
	// one puff
	CHECK(Grown(0) < Grown(0.5f) && Grown(0.5f) < Grown(1) && Seen(0) == 0 && Seen(1) == 0 && Seen(0.12f) > 0.95f && Seen(0.6f) < Seen(0.3f));
	CHECK(NearEye(30, 40) == 0 && NearEye(400, 40) == 1);
	// a map's own textures: broken data reads nothing and goes nowhere
	int n = 0;
	const auto count = [&](const char*, const Rgb&) { n++; };
	std::vector<unsigned char> junk(400, 0xff);
	MeanColours(junk.data(), junk.size(), count);
	MeanColours(junk.data(), 3, count);
	CHECK(n == 0);
	if (argc > 1)
	{
		FILE* f = fopen(argv[1], "rb");
		std::vector<unsigned char> d;
		unsigned char buf[65536];
		for (size_t r; f && (r = fread(buf, 1, sizeof(buf), f)) > 0;)
			d.insert(d.end(), buf, buf + r);
		if (f)
			fclose(f);
		MeanColours(d.data(), d.size(), [&](const char* name, const Rgb& m) {
			n++;
			const int g = GroundOf(name, 'C');
			const Rgb q = DustColour(g, &m);
			static const char* const word[] = {"hard", "dirt", "sand", "snow", "wet", "puddle"};
			printf("%-16s %-5s mean %3.0f %3.0f %3.0f  dust %3.0f %3.0f %3.0f\n", name, word[g], m.r, m.g, m.b, q.r, q.g, q.b);
		});
		CHECK(n > 0);
	}
	printf("vehdust_test: %d checks, %d failed\n", s_n, s_bad);
	return s_bad != 0;
}
