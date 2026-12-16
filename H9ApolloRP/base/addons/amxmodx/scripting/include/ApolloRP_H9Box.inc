/*
 * ApolloRP_H9Box.inc -- H9: containers of other plugins in ARP_Inventory's window: the hold and the crates of a ship (ARP_H9Ships).
 *
 * The plugin that makes a container keeps its contents: it fills the cells (ARP_BoxSet) and is asked before anything moves (ARP_BoxAsk), with the counts as they
 * will be when the move is done. It can write both sides in one step then, and refuse. Items are the core's item numbers, which are this map's: what is stored
 * is their names.
 *
 * A player with the inventory window has the container beside his own cells and drags things across, and from one of its cells to another (ARP_BoxMove). For a game
 * without it ARP_BoxMenu asks the plugin for a menu.
 *
 * The library is "arp_inventory". A plugin that should load without it filters these natives and asks LibraryExists first.
 */

#if defined _ApolloRP_H9Box_included
	#endinput
#endif

#define _ApolloRP_H9Box_included

#define BOX_OPEN 0      // he wants to look into it
#define BOX_TAKE 1      // out of the container
#define BOX_PUT  2      // into it

// A container with this many cells (1 to 256) at a place, with a model or "" for none (a thing that is part of the map). key is its name in the books, up to 128
// characters, the same after every restart ("ship:12:0"). Its entity, or 0 when no more can be made. pev_iuser1 of the entity is ARP_Inventory's.
native ARP_BoxMake(const name[],const Float:origin[3],cells,const model[] = "",const key[] = "")

// Closes it for everyone who looks into it, and takes it away with what is in it
native ARP_BoxFree(ent)

// How many players have it open in the window now
native ARP_BoxUsers(ent)

// A cell's item and count, as the plugin has it stored; 0 of it empties the cell
native ARP_BoxSet(ent,cell,item,num)
native ARP_BoxGet(ent,cell,&item,&num)

// Takes an item that is worth nothing any more out of every body. The containers of other plugins are left to them
native ARP_BoxVoid(item)

// For a menu: what the window does, with the same checks and the same question to the plugin. How many were moved.
native ARP_BoxTake(id,ent,cell,num)
native ARP_BoxPut(id,ent,item,num)

// Before the player opens it (BOX_OPEN), or before an item goes out or in: the cell will hold boxnum of it and he will have idnum. Return 1 to refuse; nothing
// else comes between a return of 0 and the move.
forward ARP_BoxAsk(id,ent,what,cell,item,boxnum,idnum)

// The use key on a container, for a game without the window
forward ARP_BoxMenu(id,ent)

// Before num of the cell from go onto the cell to of the same container: into an empty cell or onto one of the same kind, or the two cells swap (num is all of from
// then). The player's own items do not change. Return 1 to refuse; nothing else comes between a return of 0 and the move. box_moved says what both cells will hold.
// A plugin without this forward keeps no move: the container shows it until the plugin fills the cells again.
forward ARP_BoxMove(id,ent,from,to,num)

// In ARP_BoxMove: the item and the count of the two cells when the move is done (an empty cell is 0 and 0)
stock box_moved(ent,from,to,num,&fitem,&fnum,&titem,&tnum)
{
	fitem = 0
	fnum = 0
	titem = 0
	tnum = 0
	ARP_BoxGet(ent,from,fitem,fnum)
	ARP_BoxGet(ent,to,titem,tnum)

	if(tnum < 1 || titem == fitem)
	{
		titem = fitem
		tnum = max(tnum,0) + num
		fnum -= num
		if(fnum < 1)
		{
			fitem = 0
			fnum = 0
		}
		return
	}

	new item = fitem,n = fnum
	fitem = titem
	fnum = tnum
	titem = item
	tnum = n
}
