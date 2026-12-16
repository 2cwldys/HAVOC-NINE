/*
 * ApolloRP_H9Ships.inc -- H9: what other plugins may ask ARP_H9Ships (docs\ARP_SHIPS.txt).
 *
 * The library is "arp_h9ships". A plugin that should load without it filters these natives and asks LibraryExists first.
 */

#if defined _ApolloRP_H9Ships_included
	#endinput
#endif

#define _ApolloRP_H9Ships_included

// What a member of a ship's crew may do. Its owner may do all of it.
#define RIGHT_BOARD   1
#define RIGHT_CARGO   2
#define RIGHT_FUEL    4
#define RIGHT_STASH   8      // stash, bring out and recall
#define RIGHT_LAUNCH  16
#define RIGHT_SCUTTLE 32
#define RIGHT_CREW    64
#define RIGHT_ALL     127
#define RIGHT_NUM     7

// The rights (RIGHT_*) a player has on the ship with this number: 0 for a stranger, RIGHT_ALL for its owner
native ARP_ShipRight(id,ship)

// The name of the ship with this number in out; 0 when there is no such ship
native ARP_ShipName(ship,out[],len)
