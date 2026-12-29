// What Strategy's surfaces are made of (common/h9_stmaterial.h) and what a round sounds like on them (h9_stimpact_calc.h), without the engine.
#include "../../common/h9_stmaterial.h"
#include "../h9_stimpact_calc.h"

#include <stdio.h>
#include <string.h>

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}

int main()
{
	static const struct { const char* name; char is; } t[] = {{"st_dust", 'D'}, {"ST_DUSTGRAV", 'D'}, {"st_sand", 'D'}, {"st_gravel", 'D'}, {"st_mudsilt", 'D'},
		{"st_scorchdust", 'D'}, {"st_oildust", 'D'}, {"st_rock", 'C'}, {"st_conc", 'C'}, {"st_pad", 'C'}, {"st_brick", 'C'}, {"st_iron", 'M'}, {"st_rust", 'M'},
		{"st_corr", 'M'}, {"st_sleeper", 'W'}, {"st_lampred", 'Y'}, {"!st_toxic", 'C'}, {"st_wind2", 0}, {"stone", 0}, {"rock", 0}, {"", 0}, {"s", 0}, {"st", 0}, {"st_", 0}};
	for (const auto& c : t)
		Expect(H9St_Material(c.name) == c.is, c.name);
	Expect(H9St_Material(nullptr) == 0 && H9St_Material("st_averyveryverylongname") == 0, "no name, a long one");

	using namespace h9imp;
	Expect(Of('D') == EARTH && Of('M') == METAL && Of('G') == METAL && Of('W') == WOOD && Of('C') == STONE && Of('T') == STONE && Of(0) == STONE, "what a letter sounds like");
	const char all[] = "DCMW";
	for (int k = 0; k < 4; k++)
	{
		int ric = 0;
		bool seen[5] = {};
		for (int roll = 0; roll < 100; roll++)
		{
			char file[48];
			float v = 0;
			ric += Pick(all[k], roll, file, sizeof(file), v);
			const int n = file[strlen(file) - 5] - '0';
			Expect(!strncmp(file, "h9/imp/", 7) && n >= 1 && n <= SoundOf((Kind)k).files && v > 0 && v <= 1, "a file that exists");
			seen[n] = true;
		}
		Expect(ric == SoundOf((Kind)k).ricochet, "as many ricochets as it says");
		for (int n = 1; n <= SoundOf((Kind)k).files; n++)
			Expect(seen[n], "every file is used");
	}
	bool rings = false;
	Expect(ModelOf("models/h9/strategy/st_tank.mdl", rings) == 'M' && rings && ModelOf("models/h9/strategy/st_supply_wreck.mdl", rings) == 'M' && rings, "a vehicle, which the server rings");
	Expect(ModelOf("models/h9/strategy/st_supplydepot.mdl", rings) == 'M' && !rings && ModelOf("models/h9/strategy/st_helipad.mdl", rings) == 'M' && !rings, "a building");
	Expect(ModelOf("models/h9/strategy/st_sandbags.mdl", rings) == 'D' && ModelOf("models/h9/strategy/st_slab_a.mdl", rings) == 'C', "sandbags, concrete");
	Expect(ModelOf("models/tsm_turret_red.mdl", rings) == 'M' && !rings && ModelOf("models/player/a/a.mdl", rings) == 0 && ModelOf(nullptr, rings) == 0, "a sentry, a man");
	Expect(SoundOf(EARTH).ricochet == 0, "earth keeps the round");
	Expect(Snap(10, 500) == 0 && Snap(SNAP_MISS, 2000) == 0 && Snap(10, 2000) > Snap(100, 2000) && Snap(0, 2000) <= 1 && Snap(100, 2000) > 0, "a round that passes");

	printf("stimpact_test: %d checks, %d bad\n", s_checks, s_bad);
	return s_bad ? 1 : 0;
}
