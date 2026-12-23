// ---- H9 Strategy: where the first side's badge stands on the textures of models/h9/strategy ----------------------------------------------------
// For h9_teampaint.h: another team's own emblem takes these places. A row: the texture's name without its ending (its damaged pictures begin the
// same way), then the badge's middle and radius in pixels, quarter turns, whether it stands mirrored, whether it is paint on a light plate; and
// for a badge under 12 pixels, too small for most emblems, where on the plate a bigger one has room, or -1: none is put there. Found by
// laying the badge over every texture; a new model with a badge needs its rows here, or it keeps the first side's badge under another colour.
#pragma once

#include "h9_teampaint.h"
#include <string.h>

namespace h9paint
{
struct MarkRow { const char* stem; Badge at; };
const MarkRow MARKS[] = {
	{"st_aatower_blue", {121.5f, 203.5f, 8.0f, 0, false, false}},
	{"st_aatower_blue", {41.5f, 15.5f, 8.0f, 0, false, false}},
	{"st_aatower_blue", {187.5f, 46.5f, 8.0f, 0, false, false}},
	{"st_aatower_blue", {177.5f, 188.5f, 8.5f, 0, false, false}},
	{"st_apc_msr", {157.5f, 339.5f, 17.0f, 2, false, false}},
	{"st_apc_msr", {308.5f, 134.5f, 7.0f, 2, false, false}},
	{"st_apc_msr", {380.5f, 241.5f, 7.0f, 3, false, false}},
	{"st_apc_msr", {216.5f, 74.5f, 4.5f, 3, false, false, 217.0f, 76.0f, 6.0f}},
	{"st_apc_msr", {371.5f, 150.5f, 7.0f, 1, false, false}},
	{"st_apc_msr", {381.5f, 196.5f, 7.0f, 1, false, false}},
	{"st_apc_msr", {446.5f, 166.5f, 4.2f, 1, false, false, 445.5f, 170.0f, 6.2f}},
	{"st_armory_roof_msr", {100.5f, 84.5f, 29.5f, 2, true, false}},
	{"st_armory_wall_msr", {41.5f, 45.5f, 15.5f, 2, true, true}},
	{"st_arty_msr", {442.5f, 101.5f, 4.5f, 2, false, false, 443.5f, 101.5f, 6.0f}},
	{"st_arty_msr", {101.5f, 80.5f, 4.5f, 2, false, false, 102.0f, 80.5f, 6.0f}},
	{"st_arty_msr", {41.5f, 209.5f, 6.5f, 3, false, false}},
	{"st_arty_msr", {413.5f, 68.5f, 4.5f, 2, false, false, 413.5f, 68.5f, 6.0f}},
	{"st_arty_msr", {318.5f, 328.5f, 6.5f, 1, false, false}},
	{"st_arty_msr", {437.5f, 68.5f, 4.5f, 2, false, false, 437.5f, 68.5f, 6.0f}},
	{"st_arty_msr", {238.5f, 198.5f, 10.5f, 3, false, false}},
	{"st_atgun_blue", {34.0f, 46.0f, 18.8f, 0, false, false}},
	{"st_atgun_blue", {144.5f, 46.0f, 18.8f, 0, false, false}},
	{"st_barracks_flag_msr", {42.5f, 29.5f, 20.5f, 2, true, false}},
	{"st_barracks_flag_msr", {34.5f, 98.5f, 20.5f, 2, false, false}},
	{"st_barracks_roof_msr", {156.5f, 67.5f, 19.0f, 2, true, false}},
	{"st_barracks_roof_msr", {76.5f, 154.5f, 12.5f, 2, true, true}},
	{"st_buggy_msr", {298.5f, 223.5f, 7.5f, 0, false, false}},
	{"st_buggy_msr", {214.5f, 173.5f, 4.2f, 3, false, false, 214.5f, 173.0f, 6.0f}},
	{"st_depot_shed_msr", {217.5f, 49.5f, 18.0f, 2, true, true}},
	{"st_depot_slab_msr", {155.5f, 63.5f, 14.5f, 2, true, true}},
	{"st_factory_roof_msr", {101.5f, 77.5f, 15.5f, 2, true, false}},
	{"st_factory_wall_msr", {51.5f, 138.5f, 14.0f, 2, false, true}},
	{"st_gunship_msr", {452.5f, 456.5f, 10.0f, 0, false, false}},
	{"st_gunship_msr", {446.5f, 493.5f, 10.0f, 1, false, false}},
	{"st_gunship_msr", {110.5f, 148.5f, 10.0f, 1, false, false}},
	{"st_gunship_msr", {41.5f, 55.5f, 10.0f, 1, false, false}},
	{"st_heli_msr", {21.5f, 429.5f, 6.0f, 0, false, false}},
	{"st_heli_msr", {222.5f, 182.5f, 4.2f, 1, false, false, 0, 0, -1}},
	{"st_heli_msr", {245.5f, 202.5f, 4.2f, 3, false, false, 239.5f, 203.0f, 8.0f}},
	{"st_helipad_deck_msr", {101.5f, 19.5f, 6.5f, 2, true, true}},
	{"st_lab_roof_msr", {123.5f, 46.5f, 23.5f, 2, true, true}},
	{"st_supply_msr", {147.5f, 218.5f, 10.0f, 3, false, false}},
	{"st_supply_msr", {357.5f, 289.5f, 6.0f, 1, false, false}},
	{"st_supply_msr", {171.5f, 163.5f, 5.5f, 1, false, false, 171.5f, 163.5f, 6.0f}},
	{"st_supply_msr", {343.5f, 357.5f, 6.0f, 3, false, false}},
	{"st_supply_msr", {214.5f, 215.5f, 9.0f, 3, false, false}},
	{"st_supply_msr", {141.5f, 163.5f, 5.5f, 1, false, false, 141.5f, 163.5f, 6.0f}},
	{"st_supply_msr", {333.5f, 299.5f, 5.5f, 1, false, false, 333.5f, 299.5f, 6.0f}},
	{"st_supply_msr", {347.5f, 186.5f, 5.0f, 1, false, false, 0, 0, -1}},
	{"st_supply_msr", {347.5f, 233.5f, 5.5f, 3, false, false, 347.5f, 233.5f, 6.0f}},
	{"st_supply_msr", {340.5f, 496.5f, 5.0f, 3, false, false, 0, 0, -1}},
	{"st_rtower_team_msr", {32.5f, 33.0f, 3.0f, 0, false, false, 33.0f, 31.0f, 7.0f}},
	{"st_rtower_team_msr", {10.5f, 54.0f, 3.0f, 0, false, false, 10.5f, 52.0f, 7.5f}},
	{"st_sdepot_front_msr", {33.5f, 33.5f, 24.0f, 1, true, false}},
	{"st_tank_msr", {58.5f, 447.5f, 14.0f, 2, false, false}},
	{"st_tank_msr", {43.5f, 246.5f, 15.5f, 0, false, false}},
	{"st_tank_msr", {318.5f, 119.5f, 5.0f, 1, false, false, 0, 0, -1}},
	{"st_tank_msr", {424.5f, 117.5f, 6.5f, 1, false, false}},
	{"st_tank_msr", {424.5f, 159.5f, 6.5f, 1, false, false}},
	{"st_tank_msr", {423.5f, 207.5f, 6.5f, 1, false, false}},
	{"st_tank_msr", {399.5f, 288.5f, 5.0f, 1, false, false, 400.0f, 287.0f, 6.2f}},
	{"st_tank_msr", {337.5f, 121.5f, 4.7f, 1, false, false, 0, 0, -1}},
	{"st_tank_msr", {399.5f, 201.5f, 4.7f, 1, false, false, 0, 0, -1}},
	{"st_tank_msr", {424.5f, 296.5f, 6.0f, 1, false, false}},
	{"st_tower_blue", {57.5f, 69.5f, 15.5f, 0, true, false}},
	{"st_tower_blue", {104.5f, 73.5f, 15.5f, 0, true, false}},
	{"st_truck_msr", {71.5f, 228.5f, 4.5f, 1, false, false, 71.0f, 228.5f, 6.0f}},
	{"st_truck_msr", {309.5f, 261.5f, 4.5f, 1, false, false, 309.0f, 261.0f, 6.0f}},
	{"st_truck_msr", {385.5f, 403.5f, 7.5f, 2, false, false}},
	{"st_truck_msr", {137.5f, 232.5f, 4.5f, 1, false, false, 138.0f, 232.5f, 6.0f}},
	{"st_truck_msr", {375.5f, 126.5f, 7.5f, 2, false, false}},
	{"st_truck_msr", {269.5f, 128.5f, 15.0f, 3, false, false}},
	{"st_truck_msr", {27.5f, 172.5f, 16.0f, 3, false, false}},
	{"st_truck_msr", {120.5f, 231.5f, 4.5f, 1, false, false, 120.5f, 230.5f, 6.0f}},
};

inline std::vector<Badge> MarksOf(const char* texture)
{
	std::vector<Badge> o;
	for (const MarkRow& m : MARKS)
		if (0 == strncmp(texture, m.stem, strlen(m.stem)))
			o.push_back(m.at);
	return o;
}
} // namespace h9paint
