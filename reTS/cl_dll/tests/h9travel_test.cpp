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

static h9go::Srv S(const char* address, const char* map, int players, int max, bool up = true)
{
	h9go::Srv s = {};
	snprintf(s.address, sizeof(s.address), "%s", address);
	snprintf(s.name, sizeof(s.name), "%s", address);
	snprintf(s.map, sizeof(s.map), "%s", map);
	s.players = players;
	s.max = max;
	s.up = up;
	return s;
}

static int Pick(const h9go::Srv* s, int n, int room, int* which)
{
	return h9go::PickReturn(s, n, room, which);
}

// "Return to the hive" in a game that looks for the server itself (ARP_H9Gate's H9Go "hive")
static void TestHive()
{
	// the word, with how many go
	int room = 0;
	CHECK(h9go::HiveParse("hive", &room) && room == 1);
	CHECK(h9go::HiveParse("hive 3", &room) && room == 3);
	CHECK(h9go::HiveParse("hive 64", &room) && room == 64);
	CHECK(!h9go::HiveParse("hive 0", &room));
	CHECK(!h9go::HiveParse("hive 65", &room));
	CHECK(!h9go::HiveParse("hive 123", &room));
	CHECK(!h9go::HiveParse("hive ", &room));
	CHECK(!h9go::HiveParse("hive3", &room));
	CHECK(!h9go::HiveParse("hive 3;quit", &room));
	CHECK(!h9go::HiveParse("hive 203.0.113.10:27015", &room));
	CHECK(!h9go::HiveParse("Hive", &room));
	CHECK(!h9go::HiveParse("hives", &room));
	CHECK(!h9go::HiveParse(NULL, &room));
	CHECK(!h9go::HiveParse("hive", NULL));
	// and it is no other word
	char adv[48];
	int slot;
	CHECK(!h9go::AdvParse("hive", adv, sizeof(adv), &slot));
	CHECK(!h9go::IsFollow("hive"));
	CHECK(h9go::ShipOf("hive") == 0);
	CHECK(!h9go::AddressOk("hive"));
	CHECK(!h9go::HiveParse("follow", &room));
	CHECK(!h9go::HiveParse("adv adv_hoth", &room));

	// havoc9.org's list: only o and r, each address once, only whole addresses
	char list[8][h9go::ADDRESS_SIZE];
	CHECK(h9go::ListAuthenticated(" 203.0.113.10:27015=o 198.51.100.2:27016=m 198.51.100.3:27015=r ", list, 8) == 2);
	CHECK(!strcmp(list[0], "203.0.113.10:27015") && !strcmp(list[1], "198.51.100.3:27015"));
	CHECK(h9go::ListAuthenticated(" ", list, 8) == 0);
	CHECK(h9go::ListAuthenticated("", list, 8) == 0);
	CHECK(h9go::ListAuthenticated(NULL, list, 8) == 0);
	CHECK(h9go::ListAuthenticated(" 203.0.113.10:27015=o 203.0.113.10:27015=r ", list, 8) == 1);
	CHECK(h9go::ListAuthenticated(" 203.0.113.10:27015=ok 1.2.3.4:5=r ", list, 8) == 1 && !strcmp(list[0], "1.2.3.4:5"));
	CHECK(h9go::ListAuthenticated(" connect;quit=o 1.2.3.4:5=o ", list, 8) == 1 && !strcmp(list[0], "1.2.3.4:5"));
	CHECK(h9go::ListAuthenticated(" 1.2.3.4:5=o 1.2.3.5:5=o 1.2.3.6:5=o ", list, 2) == 2);
	CHECK(h9go::ListAuthenticated(" 1.2.3.4:5=o", list, 8) == 1);
	CHECK(h9go::ListAuthenticated(" 1111.2.3.4:5=o 255.255.255.255:65535=r ", list, 8) == 1 && !strcmp(list[0], "255.255.255.255:65535"));
	CHECK(h9go::ListAuthenticated(" 1.2.3.4:5= 1.2.3.6:5=o ", list, 8) == 1 && !strcmp(list[0], "1.2.3.6:5"));

	// a server's details
	char v[40];
	const char* info = "\\gamedir\\ts\\current\\5\\max\\32\\map\\h9_tsrp_hive\\hostname\\HAVOC 9 Hive";
	CHECK(h9go::InfoValue(info, "map", v, sizeof(v)) && !strcmp(v, "h9_tsrp_hive"));
	CHECK(h9go::InfoValue(info, "current", v, sizeof(v)) && !strcmp(v, "5"));
	CHECK(h9go::InfoValue(info, "hostname", v, sizeof(v)) && !strcmp(v, "HAVOC 9 Hive"));
	CHECK(h9go::InfoValue(info, "gamedir", v, sizeof(v)) && !strcmp(v, "ts"));
	CHECK(!h9go::InfoValue(info, "ma", v, sizeof(v)) && !v[0]);
	CHECK(!h9go::InfoValue(info, "hive", v, sizeof(v)));
	CHECK(h9go::InfoValue(info, "hostname", v, 4) && !strcmp(v, "HAV"));
	CHECK(!h9go::InfoValue(NULL, "map", v, sizeof(v)));
	CHECK(!h9go::InfoValue("map\\x", "map", v, sizeof(v)));
	CHECK(h9go::InfoValue("\\map\\", "map", v, sizeof(v)) && !v[0]);

	// the maps
	CHECK(h9go::HiveMap("h9_tsrp_hive"));
	CHECK(h9go::HiveMap("H9_TSRP_HIVE"));
	CHECK(!h9go::HiveMap("h9_tsrp_hive2"));
	CHECK(!h9go::HiveMap("h9_tsrp_hiv"));
	CHECK(!h9go::HiveMap(NULL));
	CHECK(h9go::CityMap("h9_tsrp_newbyzantium"));
	CHECK(h9go::CityMap("h9_tsrp_hive")); // a city too: PickReturn takes it first
	CHECK(!h9go::CityMap("h9_tsrp_space"));
	CHECK(h9go::CityMap("h9_tsrp_spaceport"));
	CHECK(!h9go::CityMap("h9_tsrp_test"));
	CHECK(!h9go::CityMap("h9_tsrp_city_TEST2"));
	CHECK(!h9go::CityMap("h9_tsrp_"));
	CHECK(!h9go::CityMap("adv_space_derelict_1"));
	CHECK(!h9go::CityMap("rp_city"));
	CHECK(!h9go::CityMap(NULL));

	int which = 7;
	// 1. the hive server with the most players that has room
	{
		h9go::Srv s[] = {S("1.0.0.1:1", "h9_tsrp_newbyzantium", 20, 32), S("1.0.0.2:1", "h9_tsrp_hive", 3, 32),
			S("1.0.0.3:1", "h9_tsrp_hive", 9, 32), S("1.0.0.4:1", "h9_tsrp_hive", 30, 32), S("1.0.0.5:1", "h9_tsrp_hive", 40, 64, false)};
		CHECK(Pick(s, 5, 1, &which) == h9go::PICK_HIVE && which == 3);
		CHECK(Pick(s, 5, 2, &which) == h9go::PICK_HIVE && which == 3); // just fits
		CHECK(Pick(s, 5, 3, &which) == h9go::PICK_HIVE && which == 2); // the fullest has no room for three
		CHECK(Pick(s, 3, 1, &which) == h9go::PICK_HIVE && which == 2); // the hive before a fuller city
		h9go::Srv tie[] = {S("1.0.0.2:1", "h9_tsrp_hive", 4, 32), S("1.0.0.3:1", "h9_tsrp_hive", 4, 32)};
		CHECK(Pick(tie, 2, 1, &which) == h9go::PICK_HIVE && which == 0); // of two as full, the first
		h9go::Srv nomax[] = {S("1.0.0.2:1", "H9_TSRP_HIVE", 4, 0)};
		CHECK(Pick(nomax, 1, 8, &which) == h9go::PICK_HIVE && which == 0); // slots not said: it counts as room
	}
	// 2. no hive with room: another open city with room, the busiest
	{
		h9go::Srv s[] = {S("1.0.0.1:1", "h9_tsrp_hive", 32, 32), S("1.0.0.2:1", "h9_tsrp_newbyzantium", 5, 32),
			S("1.0.0.3:1", "h9_tsrp_space", 30, 32), S("1.0.0.4:1", "adv_space_derelict_1", 25, 32), S("1.0.0.5:1", "h9_tsrp_test", 20, 32),
			S("1.0.0.6:1", "h9_tsrp_harbour", 12, 32), S("1.0.0.7:1", "h9_tsrp_harbour", 28, 32, false), S("1.0.0.8:1", "h9_tsrp_mars", 31, 32)};
		CHECK(Pick(s, 8, 1, &which) == h9go::PICK_CITY && which == 7);
		CHECK(Pick(s, 8, 2, &which) == h9go::PICK_CITY && which == 5); // mars has room for one only
		CHECK(Pick(s, 7, 1, &which) == h9go::PICK_CITY && which == 5);
		CHECK(Pick(s, 3, 1, &which) == h9go::PICK_CITY && which == 1);
	}
	// 3. neither: none (the hive in the player's own game, or a message)
	{
		h9go::Srv s[] = {S("1.0.0.1:1", "h9_tsrp_hive", 32, 32), S("1.0.0.2:1", "h9_tsrp_space", 0, 32), S("1.0.0.3:1", "adv_space_derelict_1", 0, 32),
			S("1.0.0.4:1", "h9_tsrp_hive", 0, 32, false), S("1.0.0.5:1", "h9_tsrp_newbyzantium", 31, 32), S("1.0.0.6:1", "", 0, 32)};
		CHECK(Pick(s, 6, 2, &which) == h9go::PICK_NONE && which == -1);
		CHECK(Pick(s, 6, 1, &which) == h9go::PICK_CITY && which == 4);
		which = 7;
		CHECK(Pick(s, 0, 1, &which) == h9go::PICK_NONE && which == -1);
		CHECK(Pick(NULL, 3, 1, &which) == h9go::PICK_NONE && which == -1);
		CHECK(Pick(s, 6, 2, NULL) == h9go::PICK_NONE);
	}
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

	TestHive();
	printf("%d passed, %d failed\n", s_pass, s_fail);
	return s_fail ? 1 : 0;
}
