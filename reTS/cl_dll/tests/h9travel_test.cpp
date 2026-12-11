// ---- H9 travel: the words h9_travel.cpp reads (h9_travel_calc.h), with no engine ---------------------------------------------------------------
//   cmake --build <dir> --target h9travel_test --config Release, then run h9travel_test
#include "h9_travel_calc.h"

#include <stdio.h>

static int s_fail = 0, s_pass = 0;
#define CHECK(c) do { if (c) s_pass++; else { s_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static bool Adv(const char* s, const char* map, int slot)
{
	char out[48] = "x";
	int got = -1;
	return h9go::AdvParse(s, out, sizeof(out), &got) && !strcmp(out, map) && got == slot;
}

static bool NotAdv(const char* s)
{
	char out[48];
	int got = 0;
	return !h9go::AdvParse(s, out, sizeof(out), &got);
}

int main()
{
	CHECK(Adv("adv adv_hoth", "adv_hoth", 0));
	CHECK(Adv("adv adv_c1a0_2", "adv_c1a0_2", 0));
	CHECK(Adv("adv adv_hoth 3", "adv_hoth", 3));
	CHECK(Adv("adv adv_hoth 12", "adv_hoth", 12));
	CHECK(NotAdv("adv adv_"));          // no name
	CHECK(NotAdv("adv hoth"));          // not an adventure map
	CHECK(NotAdv("adv h9_tsrp_hive"));  // the gate never names a city
	CHECK(NotAdv("adv adv_x;quit"));    // part of a console command
	CHECK(NotAdv("adv adv_x y"));
	CHECK(NotAdv("adv adv_x "));
	CHECK(NotAdv("adv adv_x 123"));
	CHECK(NotAdv("adv adv_x 1;"));
	CHECK(NotAdv("adv adv_X"));
	CHECK(NotAdv("adv adv_../x"));
	CHECK(NotAdv("adv adv_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa")); // too long
	CHECK(NotAdv("aboard"));
	CHECK(NotAdv("h9_tsrp_space 12"));
	CHECK(NotAdv("203.0.113.10:27015"));
	CHECK(!h9go::AdvParse(NULL, NULL, 0, NULL));
	// the other words are not read as a gate
	CHECK(h9go::ShipOf("adv adv_hoth") == 0);
	CHECK(!h9go::AddressOk("adv adv_hoth"));
	CHECK(h9go::ShipOf("h9_tsrp_space 12") == 12);
	CHECK(h9go::AddressOk("203.0.113.10:27015"));
	// following a leader: the word alone, never with a game or an address
	CHECK(h9go::IsFollow("follow"));
	CHECK(!h9go::IsFollow("follow 203.0.113.10:27015"));
	CHECK(!h9go::IsFollow("follow;quit"));
	CHECK(!h9go::IsFollow("Follow"));
	CHECK(!h9go::IsFollow(""));
	CHECK(!h9go::IsFollow(NULL));
	CHECK(NotAdv("follow"));
	CHECK(h9go::ShipOf("follow") == 0);
	CHECK(!h9go::AddressOk("follow"));

	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
