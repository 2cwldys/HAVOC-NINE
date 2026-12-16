/*
 * ApolloRP_H9Piece.inc -- H9: pay by work, for the jobs that ARP_H9PiecePay pays so (docs\ARP_FACTORY_PAY.txt).
 *
 * A plugin whose players do work (search the trash, craft, repair a bench) says so with h9_piece_work; ARP_H9PiecePay decides whether the player is paid for
 * it (his job, whether he is at his keys, the cap of a payday) and how much (configs\arp\piecepay.ini), and adds it to what the core pays him at the next payday.
 * A plugin that calls it needs no ARP_H9PiecePay: its native filter has to let ARP_H9AddEarned through, and h9_piece_work asks only when the library is there.
 */

#if defined _ApolloRP_H9Piece_included
	#endinput
#endif

#define _ApolloRP_H9Piece_included

#include <amxmodx>

// Work done: units of the work named why (a line of piecepay.ini: "trash" things found, "craft" seconds of crafting, "repair" percent of a bench repaired).
// Returns the dollars added to the player's pay, 0 for none.
native ARP_H9AddEarned(id,amount,const why[])

// The same, when ARP_H9PiecePay runs; else nothing
stock h9_piece_work(id,amount,const why[])
{
	if(amount < 1 || !LibraryExists("arp_h9piece",LibType_Library))
		return 0

	return ARP_H9AddEarned(id,amount,why)
}
