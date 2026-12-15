/*
 * ApolloRP_H9Mining.inc -- H9: what ARP_H9Mining (the crystals, Spice, docs\ARP_MINING.txt) tells other plugins.
 *
 * SPICE. A dose starts in ARP_H9Mining's spice_on(id) and ends in its spice_off(id). Another plugin asks whether a player is on Spice with the native below
 * (library "arp_h9mining"), or without the library by callfunc: public H9Spice_Left(id) in ARP_H9Mining.amxx answers the whole seconds that are left, 0 when he is
 * not on Spice. The forwards are fired at the start and at the end of a dose (a dose taken again while one lasts renews the time and fires ARP_H9_SpiceOn again,
 * with renewed 1).
 *
 * THE ADDICTION (arp_h9_spice_addiction). ARP_H9SpiceAddiction(id) below, or by callfunc public H9Spice_Addiction(id): the character's addiction, 0 to 100 (-1: none on
 * this server). public H9Spice_Cure(id, pay) cures it, paid from the wallet (arp_h9_spice_cure_price) when pay is 1: 1 cured, 0 nothing to cure, -1 he cannot pay,
 * -2 no addiction here (ARP_NPCs' doctors call it). msscript's field doctor uses the server command arp_h9_spice_cure <entindex> [ask], answered in
 * arp_h9_spice_cure_got. ARP_H9Central carries it with the central character by callfunc: H9Central_AddictLoad, H9Central_AddictGet, H9Central_AddictDrop.
 *
 * THE LAW. ARP_H9Wanted asks by callfunc: public H9Mine_Contraband(item) (1: a crystal kind with contraband 1 in crystals.ini, or Spice) and public
 * H9Mine_Fine(item) (the fine for each unit of it a search finds, 0 when there is none of its own and the search's flat arp_h9_law_fine counts).
 */

#if defined _ApolloRP_H9Mining_included
	#endinput
#endif

#define _ApolloRP_H9Mining_included

#include <amxmodx>

// A plugin that calls the native and should load without ARP_H9Mining lets it through its native filter and calls it only while LibraryExists("arp_h9mining",
// LibType_Library) (h9_spice_until does both checks but the filter). The game time (get_gametime) at which the player's dose of Spice ends; 0.0 when he is not on Spice
native Float:ARP_H9SpiceUntil(id)

stock Float:h9_spice_until(id)
{
	if(!LibraryExists("arp_h9mining",LibType_Library))
		return 0.0

	return ARP_H9SpiceUntil(id)
}

// The character's addiction to Spice, 0 to 100; -1 when this server has none (arp_h9_spice_addiction 0)
native ARP_H9SpiceAddiction(id)

// A dose begins (renewed 1: he was on Spice already and the time starts again) and ends (dead 1: he died or left, and nothing of his health was changed back)
forward ARP_H9_SpiceOn(id,renewed)
forward ARP_H9_SpiceOff(id,dead)
