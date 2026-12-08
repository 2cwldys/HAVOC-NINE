// HAVOC 9: what other files may ask about the ships that stand on the map (h9_subbsp.cpp). ASCII only.
#pragma once

#include <string>

struct H9Ship
{
	CBaseEntity* entity = nullptr; // the ship itself; its origin is the BSP's 0 0 0
	const char* bsp = "";		   // maps/ships/x.bsp
	Vector mins, maxs;			   // its bounds, from its origin
	int bay = 0;				   // the bay it stands in, 0 = placed by the map
	bool parked = false;		   // false while it lands or takes off
};

bool H9Ship_Around(const Vector& point, H9Ship& ship);		// the ship whose bounds hold this point
bool H9Ship_Find(const char* bsp, int bay, H9Ship& ship);	// a ship of this kind in this bay; nullptr = any kind, -1 = anywhere
CBaseEntity* H9Ship_Part(const H9Ship& ship, const char* name); // the ship's own entity of that name, as its BSP names it
bool H9Ship_PortTakes(const char* map, int bay, const char* bsp, std::string& why); // a map not loaded now: has it the bay, and this ship?
void H9Ship_Thrust(const H9Ship& ship, bool on);
void H9Ship_Clamps(const H9Ship& ship);
