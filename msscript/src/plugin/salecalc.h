// msscript: what a salesman pays for a piece of the adventure's gear, against what he pays for the plain item it is (Apollo RP's
// ARP_NPCs asks it by msscript_gear_worth, gearshare.cpp, and then applies his own price as for anything else). Two factors:
//   its rating   1 at a plain item's rating (rolls.h MSROLL_PLAIN_RATING, 80), 1/160 more or less for each point above or below,
//                from 0.6 to 2.2: a Worn piece of rating 40 brings 0.75, a Fine one of 120 1.25, a Singular one of 240 2.0
//   its condition  1 as new, 0.8/15 less for each of the 15 steps of wear (inventory.h MSSTATE_WEAR), a fifth for a broken one
// The worth is their product. Host-free: the plugin and the harness's --selftest (selftest.h) share it.
#pragma once

#define MSSALE_PLAIN_RATING 80 // rolls.h MSROLL_PLAIN_RATING (gearshare.cpp checks that they agree)
#define MSSALE_RATING_STEP 160.0f
#define MSSALE_RATING_LEAST 0.6f
#define MSSALE_RATING_MOST 2.2f
#define MSSALE_WEAR_STEPS 15 // inventory.h MSSTATE_WEAR_MAX
#define MSSALE_BROKEN 0.2f   // what a broken one brings

inline float MSSale_RatingFactor(int Rating)
{
	const float f = 1.0f + (Rating - MSSALE_PLAIN_RATING) / MSSALE_RATING_STEP;
	return f < MSSALE_RATING_LEAST ? MSSALE_RATING_LEAST : (f > MSSALE_RATING_MOST ? MSSALE_RATING_MOST : f);
}

inline float MSSale_ConditionFactor(int Wear)
{
	const int w = Wear < 0 ? 0 : (Wear > MSSALE_WEAR_STEPS ? MSSALE_WEAR_STEPS : Wear);
	return 1.0f - (1.0f - MSSALE_BROKEN) * w / MSSALE_WEAR_STEPS;
}

// rating: the item's (a plain one's is MSSALE_PLAIN_RATING); wear: 0 as new to MSSALE_WEAR_STEPS broken
inline float MSSale_Worth(int Rating, int Wear) { return MSSale_RatingFactor(Rating) * MSSale_ConditionFactor(Wear); }

// The checks (selftest.h runs them): Check(verdict, what was checked)
static void MSSale_SelfTest(void (*Check)(bool Ok, const char *pszWhat))
{
	const auto Near = [](float a, float b) { return a - b < 0.0005f && b - a < 0.0005f; };
	Check(Near(MSSale_Worth(MSSALE_PLAIN_RATING, 0), 1.0f), "sale: a plain item as new is worth its price");
	Check(Near(MSSale_RatingFactor(40), 0.75f), "sale: a rating of 40 brings 0.75");
	Check(Near(MSSale_RatingFactor(120), 1.25f), "sale: a rating of 120 brings 1.25");
	Check(Near(MSSale_RatingFactor(240), 2.0f), "sale: a rating of 240 brings 2.0");
	Check(Near(MSSale_RatingFactor(0), MSSALE_RATING_LEAST), "sale: no rating is less than the least");
	Check(Near(MSSale_RatingFactor(1000), MSSALE_RATING_MOST), "sale: no rating is more than the most");
	Check(Near(MSSale_ConditionFactor(0), 1.0f), "sale: as new, the whole");
	Check(Near(MSSale_ConditionFactor(MSSALE_WEAR_STEPS), MSSALE_BROKEN), "sale: broken, a fifth");
	Check(Near(MSSale_ConditionFactor(99), MSSALE_BROKEN) && Near(MSSale_ConditionFactor(-3), 1.0f), "sale: wear out of its range is held in it");
	bool Better = true;
	for (int r = 20; r < 260; r += 5)
		for (int w = 0; w < MSSALE_WEAR_STEPS; w++)
			Better = Better && MSSale_Worth(r + 5, w) >= MSSale_Worth(r, w) && MSSale_Worth(r, w) > MSSale_Worth(r, w + 1);
	Check(Better, "sale: a better rating never brings less, more wear always brings less");
	Check(Near(MSSale_Worth(200, 15), 1.75f * 0.2f), "sale: the worth is the two factors' product");
}
