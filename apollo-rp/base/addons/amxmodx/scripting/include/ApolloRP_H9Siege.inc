/*
 * ApolloRP_H9Siege.inc -- H9: the sieges of the hive's towns. ARP_Siege keeps the state (which town is in siege, who holds it, who claimed it); ARP_SiegeClaim, ARP_SiegeDoors and ARP_SiegeAlarm ask it.
 * A holder is a SIDE (ApolloRP_H9Teams.inc): one of the three numbers below, or ARP_H9_SIDE_BASE + the number of a player-made faction.
 * A town is named by its key in siege.ini ("al", "pc", "xe" on h9_tsrp_hive). A faction is a team number: 1 Middle Sea Republic (msr), 2 Insurrection (ins), 3 Proletarians (pro), as ApolloRP_H9Teams.inc has them.
 * While ARP_Siege idles (no siege.ini, no team play) every native answers "closed, held by 1, no claimant".
 */
#if defined _ApolloRP_H9Siege_included
    #endinput
#endif
#define _ApolloRP_H9Siege_included

#include <amxmodx>

#define ARP_H9_HOLDER_MSR 1
#define ARP_H9_HOLDER_INS 2
#define ARP_H9_HOLDER_PRO 3

// 1 while the town is in siege, else 0 (an unknown key too)
native ARP_H9_SiegeOn(const town[]);
// how many towns are in siege now
native ARP_H9_SiegeAny();
// the seconds left of the town's timed siege (arp_h9_siege_start with minutes, a writ), rounded up; 0 when it is not in siege or its siege has no time limit
native ARP_H9_SiegeLeft(const town[]);
// writes the names of the towns in siege joined with " / " ("Alexandria / Xenon City") and returns how many towns that is
native ARP_H9_SiegeNames(out[], len);
// the number of towns of siege.ini; the key of town number index (0-based, siege.ini order); the display name of a town. The two writers return the length written, 0 for no such town
native ARP_H9_TownCount();
native ARP_H9_TownKey(index, key[], len);
native ARP_H9_TownName(const town[], name[], len);
// the side that holds the town: 1, 2, 3, or a player-made faction's (1 for an unknown town)
native ARP_H9_TownHolder(const town[]);
// the side that attacks the town while it is in siege, never its holder: the one that declared the siege with a writ; for a siege that nobody declared (the cvar, the command), or whose faction is
// no more, the Insurrection, or the Republic when the Insurrection holds the town. 0 while the town is not in siege
native ARP_H9_SiegeAttacker(const town[]);
// the character key of the town's claimant, "" for none; returns its length
native ARP_H9_TownClaimant(const town[], key[], len);
// the player index of the town's claimant while he is in the game with his character loaded, else 0
native ARP_H9_TownClaimantId(const town[]);
// the town a property belongs to (property as the property natives take it, 1-based): writes the key and returns the town's index + 1; 0 when the property is in no town of siege.ini
native ARP_H9_TownOfProperty(property, town[], len);
// a player's hold on a console is about to start: 1 he may, 0 he may not and why[] says so in a short sentence the caller shows him
native ARP_H9_SiegeMayClaim(id, const town[], why[], len);
// a player's hold has filled: 1 the claim is accepted and being written (the holder changes when the database says so, then the siege ends), 0 refused (the player has been told why)
native ARP_H9_SiegeClaim(id, const town[]);
// an event or an admin gives the town to a side (1, 2, 3, or a player-made faction's): by names who did it (logged); 1 done, 0 refused (arp_h9_town_hand 0, unknown town, same faction, database). Ends that town's siege.
native ARP_H9_TownHand(const town[], faction, const by[]);

// a town entered (on 1; why "cvar", "cmd" or "writ") or left (on 0; why "claim", "admin", "gate", "timeout" or "hand") siege. ET_IGNORE, executed in plugins.ini order. Never executed for "map".
forward ARP_H9_SiegeChanged(const town[], on, const why[]);
// the holder of a town changed: after memory changed, before siege_end of a claim; claimant is a player index or 0
forward ARP_H9_TownChanged(const town[], oldfaction, newfaction, claimant);

// asked by ARP_Core at a door's pass test and at a plaque; ARP_SiegeDoors implements it, nobody else. property is 1-based; door is the func_door entity (0 if unknown); what 1 pass: returns 0 no answer, 1 passes, 2 open
// to everyone, 3 his letters do not open it; what 2 heading, 3 affiliation, 4 who: writes the words into text[] (len cells) and returns 1, or 0 for no answer (id is 0 for what 2 to 4). Any other value is read as 0.
forward ARP_H9_DoorAsk(id, property, door, what, text[], len);
// asked by ARP_Commands at arp_employ and arp_fire, after its own test said no; ARP_SiegeDoors implements it, nobody else; jobid as the job natives take it; returns 1 = he has the right, 0 = no answer
forward ARP_H9_JobRight(id, jobid);
