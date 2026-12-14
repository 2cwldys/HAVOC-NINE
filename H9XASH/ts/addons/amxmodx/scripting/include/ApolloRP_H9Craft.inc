/*
 * ApolloRP_H9Craft.inc -- H9: crafting benches (ARP_H9Craft; docs\ARP_CRAFTING.txt).
 *
 * FOR A PLUGIN THAT ANSWERS A RECIPE'S "effect = event <name>": the forward ARP_H9Crafted.
 *
 * The rest is between ARP_H9Craft and ARP_Inventory (library "arp_inventory"). What lies on a bench never leaves the player's items: ARP_Inventory holds it in its
 * cells, as an exchange does, until the thing is made. A crash, a disconnect or a shut window can lose nothing.
 */

#if defined _ApolloRP_H9Craft_included
	#endinput
#endif

#define _ApolloRP_H9Craft_included

// A recipe with "effect = event <name>" has been made: its name, the text after "event ", and how well he crafts (-1: no skill here). The things are used up already.
forward ARP_H9Crafted(id,const recipe[],const event[],level)

// ---- ARP_Inventory's

#define CRAFT_END_SHUT   0      // he shut his window
#define CRAFT_END_GONE   1      // he died, was handcuffed, left, or opened something else

#define CRAFT_OK         1
#define CRAFT_MISSING    0      // what is taken is not held any more
#define CRAFT_FULL      -1      // what is made has no room
#define CRAFT_POOR      -2      // his wallet does not hold the price

// He works at a bench from here on (window: his inventory window is opened for it). 1 when he does; when not he has been told why
native ARP_CraftBegin(id,window)

// He is done: nothing is held any more. ARP_CraftEnded is not called for it
native ARP_CraftEnd(id)

// His inventory window is there and has been told what it shows: a number that changes each time it was told everything anew (all names are to be sent again then), else 0
native ARP_CraftShown(id)

// Whether one more message may go to him in this frame (it is counted)
native ARP_CraftBudget(id)

// His game learns the names of these kinds, those it does not know yet. 1 when it knows all of them
native ARP_CraftKinds(id,const kinds[],num)

// How many more of a kind he can lay on the bench: all he has, less what is held, worn or in his hands. 0 for a quest item
native ARP_CraftFree(id,item)

// How many of a kind are held
native ARP_CraftHeld(id,item)

// Holds up to num more: of this cell, or with cell -1 of a kind wherever it lies. How many it held
native ARP_CraftHold(id,cell,item,num)
native ARP_CraftUnhold(id,item,num)

// What is in a cell of his
native ARP_CraftCell(id,cell)

// In one step or not at all: these leave what is held, those arrive, the price leaves the wallet, and he is saved. CRAFT_OK or why not. With try it is only worked out
native ARP_CraftSwap(id,const take[],const taken[],ntake,const give[],const given[],ngive,price,bool:try = false)

// A line for him, in his window or in chat (level 1: a warning)
native ARP_CraftNote(id,level,const text[])

// "h9inv c <sub> <a> <b> <c>" of a player who works at a bench
forward ARP_CraftCmd(id,const sub[],const a[],const b[],const c[])

// ARP_Inventory ended it: CRAFT_END_...
forward ARP_CraftEnded(id,why)
