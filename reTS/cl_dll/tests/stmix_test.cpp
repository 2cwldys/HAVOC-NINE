// Strategy's mix (h9_stmix_calc.h), without the engine: what a sound is, the budget, the room for the radio.
#include "h9_stmix_calc.h"

#include <stdio.h>

using namespace h9mix;

static int s_checks = 0, s_bad = 0;
static void Expect(bool ok, const char* what)
{
	s_checks++;
	if (!ok)
		s_bad++, printf("FAIL: %s\n", what);
}

int main()
{
	static const struct { const char* file; int channel; bool mine; Class is; } sorts[] = {
		{"h9/halcyon/fire.wav", 1, true, OWN_GUN}, {"turret/turret-2.wav", 1, false, GUN}, {"turret/turret_ping.wav", 4, false, OTHER},
		{"h9/halcyon/fire.wav", 1, false, GUN}, {"weapons/m4a1-fire.wav", 1, false, GUN},
		{"h9/halcyon/magout.wav", 1, true, OTHER}, {"weapons/pistol-empty.wav", 1, true, OTHER}, {"weapons/reload1.wav", 1, true, OTHER},
		{"turret/tu_fire1.wav", 1, false, GUN}, {"weapons/explode4.wav", 1, false, BLAST}, {"explo/explode2.wav", 6, false, BLAST},
		{"h9/vehicles/tank_idle.wav", 6, false, ENGINE}, {"h9/vehicles/tank_tracks.wav", 3, false, ENGINE}, {"h9/vehicles/cannon_fire.wav", 1, false, GUN},
		{"h9/vehicles/shell_impact.wav", 0, false, BLAST}, {"h9/vehicles/mg_vehicle.wav", 1, false, GUN}, {"h9/vehicles/heat_warn.wav", 2, true, OTHER},
		{"h9/vehicles/vehicle_explode.wav", 4, false, BLAST}, {"h9/vehicles/cannon_reload.wav", 3, false, OTHER},
		{"player/pl_dirt1.wav", 4, false, STEP}, {"player/pl_dirt1.wav", 4, true, OWN_STEP}, {"player/headshot1.wav", 4, false, OTHER},
		{"h9/strategy/radio/1_lost_a.wav", 612, true, RADIO}, {"h9/strategy/note_info.wav", 0, true, NOTICE}, {"h9/strategy/lance_beam.wav", 6, false, OTHER}, {"h9/strategy/zone_taken.wav", 0, true, NOTICE}, {"h9/strategy/collapse.wav", 6, false, BLAST},
		{"h9/weather/sand.wav", 6, false, AMBIENCE}, {"h9/far/rifle.wav", 610, false, FAR_FIRE}, {"h9/frag/bounce2.wav", 2, false, FRAG}, {"h9/frag/pin.wav", 1, true, OTHER}, {"h9/imp/earth1.wav", 6, false, IMPACT}, {nullptr, 0, false, OTHER}};
	for (const auto& s : sorts)
		Expect(Sort(s.file, s.channel, s.mine) == s.is, s.file ? s.file : "no file");

	const float dt = 1 / 72.0f;
	Mix m;
	for (int i = 0; i < 100; i++)
		m.Frame(dt);
	Expect(m.Gain(GUN) == Of(GUN).trim && m.Gain(RADIO) == Of(RADIO).trim, "in silence only the trims");

	// his gun alone, one shot each 0.085 s
	auto fire = [&](int guns, bool radio, float seconds) {
		float least = 9;
		for (float t = 0; t < seconds; t += dt)
		{
			m.Hear(OWN_GUN, 1, fmodf(t, 0.085f));
			for (int g = 0; g < guns; g++)
				m.Hear(GUN, 0.6f, fmodf(t + g * 0.013f, 0.09f));
			if (radio)
				m.Hear(RADIO, 0.8f, t);
			m.Frame(dt);
			least = fminf(least, m.Gain(OWN_GUN));
		}
		return least;
	};
	const float alone = (fire(0, false, 2), m.Gain(OWN_GUN));
	const float two = (fire(2, false, 2), m.Gain(OWN_GUN)), twoG = m.Gain(GUN);
	const float eight = (fire(8, false, 2), m.Gain(OWN_GUN)), eightG = m.Gain(GUN);
	Expect(alone > 0.6f, "his gun alone keeps its weight");
	Expect(two < alone && eight < two && eightG < twoG, "the more guns the lower each");
	Expect(eight / eightG > alone / Of(GUN).trim, "his own gives way less than the others'");
	const float sum = sqrtf(8 * powf(0.6f * eightG * Of(GUN).loud, 2) + powf(eight * Of(OWN_GUN).loud, 2));
	Expect(sum < 0.55f * sqrtf(8 * powf(0.6f * Of(GUN).loud, 2) + powf(Of(OWN_GUN).loud, 2)), "eight guns together at about half");
	Expect(m.Gain(STEP) == Of(STEP).trim, "a step takes no part of the cut");
	fire(8, true, 1);
	Expect(m.Gain(GUN) < eightG * (Of(GUN).duck + 0.02f) && m.Gain(RADIO) == Of(RADIO).trim, "the radio has the room");
	fire(8, false, 2);
	Expect(fabsf(m.Gain(GUN) - eightG) < 0.03f, "and gives it back");
	for (int i = 0; i < 200; i++)
		m.Frame(dt);
	Expect(fabsf(m.Gain(GUN) - Of(GUN).trim) < 0.001f, "the cut goes when it is quiet");
	for (int c = 0; c < CLASSES; c++)
	{
		const Row& r = Of((Class)c);
		Expect(r.trim > 0.2f && r.trim <= 3 && r.share >= 0 && r.share <= 1 && r.duck > 0.1f && r.duck <= 1 && r.loud >= 0 && r.fades >= 0, "the table's bounds");
	}
	printf("his gun: alone x%.2f, two others x%.2f, eight x%.2f; the others' x%.2f, x%.2f\n", alone, two, eight, twoG, eightG);
	printf("stmix: %d checks, %d bad\n", s_checks, s_bad);
	return s_bad != 0;
}
