// H9: what a weapon of The Specialists weighs, in the carry slots a player has 81 of (the "free slots" of his HUD), and whether it still fits.
// The numbers are the game library's (reTS dlls\ts_weapon_info.cpp, slotCost): tools\check-slots.mjs compares the two. Past the table (Strategy's tools) nothing is weighed.
#if defined _arp_h9slots_included
  #endinput
#endif
#define _arp_h9slots_included

#include <tsfun>

stock const H9_SLOT_COST[] =
{
	10,10,10,20,40,40,25,20,10,10,
	10,40,15,40,10,30,20,15,70,25,
	30,20,10,30,7,1,40,40,5,20,
	10,15,70,20,10,1,15,15,0,35,
	40,10,70,10,25,70,5
}

stock h9_slot_cost(weapon)
	return weapon > 0 && weapon < sizeof H9_SLOT_COST ? H9_SLOT_COST[weapon] : 0

// The slots he lacks for the weapon; 0 when it fits
stock h9_slots_lacking(id,weapon)
{
	new lacking = h9_slot_cost(weapon) - ts_getuserslots(id)
	return lacking > 0 ? lacking : 0
}

// Too few slots: he is told how many it needs and has, and nothing is made. False when it fits
stock bool:h9_slots_refuse(id,weapon,const name[])
{
	if(!h9_slots_lacking(id,weapon))
		return false

	client_print(id,print_chat,"[ARP] The %s needs %d free slots, you have %d. Put something away first.",name,h9_slot_cost(weapon),max(ts_getuserslots(id),0))
	return true
}
