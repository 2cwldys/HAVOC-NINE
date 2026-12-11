#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_Items>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Box>

// H9: ARP_H9Vault -- every character's own storage at the banks and ATMs (arp_h9_vault 1; needs ARP_Inventory).
//
// WHO: each character has one, and it is the same one at every bank and ATM. Two players at one terminal each see their own. Nobody else can open, search, seize or loot it, and a death
// leaves it alone.
//
// HOW: ARP_NPCs offers it in the bank's and the ATM's window and menus (the forward ARP_H9_Vault). It opens beside the player's inventory, as a container made for that player where he
// stands, which nothing in the world shows, and which is taken away when he is done.
//
// WHAT IS IN IT is a count for each item, by the item's name, in g_Rows. An item this map does not have stays in the count and is not shown.
//
// WHERE IT LIES. arp_h9_vault_cells 1: g_Cells has the cell of every stack as the window shows it, after each put, take and move, and the books keep it beside the counts
// (the central database as the container's cells, ARP's own in the table arp_h9_vault_cells). A storage that opens puts each stack back on its cell, as far as the counts
// go; what is left goes onto the first free cells. The cells of an item this map does not have stay kept for it. arp_h9_vault_cells 0: the cells are laid out anew each
// time it opens, the kinds in the order of g_Rows: a kind put in comes last, and a move in the window puts the kinds in the order its cells show them. The books keep the
// counts alone then, and a storage that is read again has its kinds by their names.
//
// THE BOOKS. For a central character it is the container of the kind "bank" that the central database keeps with the character (ARP_H9Central reads and writes it with the functions at the
// end of this file, in one step with the inventory). For any other it is the table arp_h9_vault, written at once with the player who made the move (ApolloRP_H9Store.inc). The states of
// the weapons in it are ARP_H9Guns', by the container's key.

#pragma dynamic 16384

#define ST_WHO "vault"
#include <ApolloRP_H9Store>

#define VAULT_SLOTS 96          // the most: a whole storage is written in one change
#define VAULT_CLASS "arp_h9_vault"
#define VAULT_AGAIN 10          // seconds until a storage that could not be read is read again

enum _:ROW
{
	R_ITEM[64],
	R_NUM
}

enum _:CELL
{
	C_AT,
	C_ITEM[64],
	C_NUM
}

new p_On
new p_Slots
new p_Cells

new bool:g_Up
new bool:g_Db                            // the table is there
new Array:g_Rows[MAX_PLAYERS + 1]        // ROW
new Array:g_Cells[MAX_PLAYERS + 1]       // CELL: the stack on each cell (arp_h9_vault_cells)
new bool:g_Have[MAX_PLAYERS + 1]         // g_Rows is the character's
new bool:g_Again[MAX_PLAYERS + 1]        // a write of it failed
new g_Seq[MAX_PLAYERS + 1]               // the read whose answer counts
new g_Next[MAX_PLAYERS + 1]              // when it may be read again
new g_Box[MAX_PLAYERS + 1]
new Float:g_Until[MAX_PLAYERS + 1]       // the box goes when nobody looks into it by then

public plugin_natives()
{
	set_module_filter("ModuleFilter")
	set_native_filter("NativeFilter")
}

public ModuleFilter(const library[])
	return equal(library,"arp_inventory") ? PLUGIN_HANDLED : PLUGIN_CONTINUE

public NativeFilter(const name[],index,trap)
	return (!trap && equal(name,"ARP_Box",7)) ? PLUGIN_HANDLED : PLUGIN_CONTINUE

public plugin_init()
{
	register_plugin("ARP - H9 Bank Storage","1.0","HAVOC 9")
	p_On = register_cvar("arp_h9_vault","0")
	p_Slots = register_cvar("arp_h9_vault_slots","32")
	p_Cells = register_cvar("arp_h9_vault_cells","0")
	register_srvcmd("arp_h9_vault_list","CmdList")
	for(new id;id <= MAX_PLAYERS;id++)
	{
		g_Rows[id] = ArrayCreate(ROW)
		g_Cells[id] = ArrayCreate(CELL)
	}
	st_order()

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	set_task(2.0,"Begin",0,"",0,"b")
	set_task(1.0,"Tick",1,"",0,"b")
}

// Once the core has its items
public Begin()
{
	if(!get_pcvar_num(p_On) || !ARP_ValidItemId(1))
		return

	remove_task(0)
	if(!LibraryExists("arp_inventory",LibType_Library))
	{
		log_amx("[ARP] vault: ARP_Inventory is not loaded: no bank storage")
		return
	}

	new Handle:conn,Handle:q = Empty_Handle
	if(st_open(conn))
		q = st_now(conn,"CREATE TABLE IF NOT EXISTS arp_h9_vault (who TEXT NOT NULL,item TEXT NOT NULL,num INTEGER NOT NULL,PRIMARY KEY(who,item))")
	if(q != Empty_Handle)
	{
		SQL_FreeHandle(q)
		q = st_now(conn,"CREATE TABLE IF NOT EXISTS arp_h9_vault_cells (who TEXT NOT NULL,cell INTEGER NOT NULL,item TEXT NOT NULL,num INTEGER NOT NULL,PRIMARY KEY(who,cell))")
	}
	if(q != Empty_Handle)
	{
		SQL_FreeHandle(q)
		g_Db = true
	}
	else
		log_amx("[ARP] vault: only central characters have a bank storage: %s",g_StErr)
	if(conn != Empty_Handle)
		SQL_FreeHandle(conn)
	g_Up = true
}

// ---------------------------------------------------------------------------------------------------------------------- the contents

// The central database keeps the characters: ARP_H9Central runs and says so. A plugin that failed to load is in the list too, and a call into it
// is a run time error (19, function not found), so its status is read first
bool:central()
{
	new pl = is_plugin_loaded("ARP_H9Central.amxx",true),status[16]
	if(pl < 0)
		return false
	get_plugin(pl,"",0,"",0,"",0,"",0,status,charsmax(status))
	if(!equal(status,"running") && !equal(status,"debug"))
		return false

	return callfunc_begin("H9Central_Keeps","ARP_H9Central.amxx") == 1 && callfunc_end() == 1
}

// His character is in play, and its storage is known
bool:in_play(id)
{
	if(!g_Have[id] || !is_user_alive(id))
		return false
	if(!central())
		return g_StKnown[id] && ARP_PlayerReady(id)
	if(callfunc_begin("H9Central_InPlay","ARP_H9Central.amxx") != 1)
		return false
	callfunc_push_int(id)

	return callfunc_end() == 1
}

row_of(id,const item[])
{
	new row[ROW]
	for(new r = ArraySize(g_Rows[id]) - 1;r >= 0;r--)
	{
		ArrayGetArray(g_Rows[id],r,row)
		if(equal(row[R_ITEM],item))
			return r
	}

	return -1
}

// num of an item in the storage, 0 for none
row_set(id,const item[],num)
{
	new row[ROW],r = row_of(id,item)
	copy(row[R_ITEM],63,item)
	row[R_NUM] = num
	if(num < 1)
	{
		if(r >= 0)
			ArrayDeleteItem(g_Rows[id],r)
	}
	else if(r >= 0)
		ArraySetArray(g_Rows[id],r,row)
	else
		ArrayPushArray(g_Rows[id],row)
}

bool:keep_cells()
	return get_pcvar_num(p_Cells) != 0

cell_of(id,at)
{
	for(new c = ArraySize(g_Cells[id]) - 1;c >= 0;c--)
		if(ArrayGetCell(g_Cells[id],c,C_AT) == at)
			return c

	return -1
}

// The stack on a cell, by the item's name; 0 of it empties the cell
cell_set(id,at,const item[],num)
{
	new cell[CELL],c = cell_of(id,at)
	if(num < 1 || !item[0])
	{
		if(c >= 0)
			ArrayDeleteItem(g_Cells[id],c)
		return
	}

	cell[C_AT] = at
	copy(cell[C_ITEM],63,item)
	cell[C_NUM] = num
	if(c >= 0)
		ArraySetArray(g_Cells[id],c,cell)
	else
		ArrayPushArray(g_Cells[id],cell)
}

// The same by this map's item number
cell_put(id,at,item,num)
{
	new name[64]
	if(item > 0 && num > 0)
		ARP_GetItemKey(item,name,charsmax(name))
	cell_set(id,at,name,num)
}

// A cell as it is in memory, into the change that is being made (ARP's own database)
cell_sql(id,const who[],at)
{
	new cell[CELL],item[132],c = cell_of(id,at)
	if(c < 0)
	{
		st_add("DELETE FROM arp_h9_vault_cells WHERE who='%s' AND cell=%d;",who,at)
		return
	}

	ArrayGetArray(g_Cells[id],c,cell)
	st_quote(item,charsmax(item),cell[C_ITEM])
	st_add("INSERT OR REPLACE INTO arp_h9_vault_cells (who,cell,item,num) VALUES ('%s',%d,'%s',%d);",who,at,item,cell[C_NUM])
}

forget(id)
{
	box_free(id)
	ArrayClear(g_Rows[id])
	ArrayClear(g_Cells[id])
	g_Have[id] = false
	g_Again[id] = false
	g_Seq[id]++
	g_Next[id] = 0
}

// The storage of a character that the central database does not keep
read_local(id)
{
	new who[72],query[400],data[3]
	forget(id)
	g_Next[id] = get_systime() + VAULT_AGAIN
	st_loaded(id)
	if(!g_StKnown[id] || !g_Db)
		return

	// the counts with the cell -1, then the cells
	st_quote(who,charsmax(who),g_StKey[id])
	if(keep_cells())
		formatex(query,charsmax(query),"SELECT -1,item,num FROM arp_h9_vault WHERE who='%s' AND num>0 UNION ALL SELECT cell,item,num FROM arp_h9_vault_cells WHERE who='%s' AND num>0 ORDER BY 1,2",who,who)
	else
		formatex(query,charsmax(query),"SELECT -1,item,num FROM arp_h9_vault WHERE who='%s' AND num>0 ORDER BY item",who)
	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = g_Seq[id]
	SQL_ThreadQuery(g_Sql,"LocalRead",query,data,sizeof(data))
}

public LocalRead(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0],row[ROW],at
	if(!is_user_connected(id) || get_user_userid(id) != data[1] || g_Seq[id] != data[2])
		return
	if(failstate != TQUERY_SUCCESS || errnum)
	{
		log_amx("[ARP] vault: a storage was not read (%s): it is read again",error)
		return
	}

	while(SQL_MoreResults(query))
	{
		at = SQL_ReadResult(query,0)
		SQL_ReadResult(query,1,row[R_ITEM],63)
		row[R_NUM] = SQL_ReadResult(query,2)
		if(at < 0)
			ArrayPushArray(g_Rows[id],row)
		else
			cell_set(id,at,row[R_ITEM],row[R_NUM])
		SQL_NextRow(query)
	}
	g_Have[id] = true
}

// Everything in a storage, written whole
write_local(id)
{
	new who[72],row[ROW],item[132]
	st_quote(who,charsmax(who),g_StKey[id])

	g_Again[id] = false
	st_begin()
	st_touch(id)
	st_add("DELETE FROM arp_h9_vault WHERE who='%s';",who)
	for(new r = ArraySize(g_Rows[id]) - 1;r >= 0;r--)
	{
		ArrayGetArray(g_Rows[id],r,row)
		st_quote(item,charsmax(item),row[R_ITEM])
		st_add("INSERT INTO arp_h9_vault (who,item,num) VALUES ('%s','%s',%d);",who,item,row[R_NUM])
	}
	if(keep_cells())
	{
		// the counts come first: the cells that do not fit into one change are laid out anew when it opens
		new cell[CELL]
		st_add("DELETE FROM arp_h9_vault_cells WHERE who='%s';",who)
		for(new c,n = ArraySize(g_Cells[id]);c < n && g_StLen < charsmax(g_St) - 400;c++)
		{
			ArrayGetArray(g_Cells[id],c,cell)
			st_quote(item,charsmax(item),cell[C_ITEM])
			st_add("INSERT INTO arp_h9_vault_cells (who,cell,item,num) VALUES ('%s',%d,'%s',%d);",who,cell[C_AT],item,cell[C_NUM])
		}
	}
	st_commit()
}

// ApolloRP_H9Store.inc: a change with this player's storage in it was not written
stock st_mark(num)
	if(num >= 1 && num <= MAX_PLAYERS && g_Have[num])
		g_Again[num] = true

// What a failed write left, one storage or player at a time
retry()
{
	static next
	new now = get_systime()
	if(!g_Db || g_StOut || now < next || central())
		return

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_Again[id] && g_Have[id] && g_StKnown[id])
		{
			next = now + 5
			write_local(id)
			return
		}

	if(st_retry())
		next = now + 5
}

// ---------------------------------------------------------------------------------------------------------------------- the container

slots()
	return clamp(get_pcvar_num(p_Slots),1,VAULT_SLOTS)

stack_of(item)
{
	if(callfunc_begin("H9Inv_Stack","ARP_Inventory.amxx") != 1)
		return 1
	callfunc_push_int(item)

	return max(1,callfunc_end())
}

box_free(id)
{
	if(g_Box[id] && pev_valid(g_Box[id]))
		ARP_BoxFree(g_Box[id])
	g_Box[id] = 0
}

// ARP_NPCs. ent 0: whether there is a storage for this player; a bank or an ATM: it opens there
public ARP_H9_Vault(id,ent)
{
	if(!g_Up || !get_pcvar_num(p_On) || id < 1 || id > MAX_PLAYERS || (!g_Db && !central()))
		return 0
	if(ent < 1)
		return 1

	if(!in_play(id))
	{
		client_print(id,print_chat,"[ARP] Your storage is not loaded yet. Try again in a moment.")
		return 1
	}

	new Float:at[3],key[64],row[ROW],cell
	box_free(id)
	pev(id,pev_origin,at)
	if(central())
		formatex(key,charsmax(key),"cship:-%d:0",id)
	else
		formatex(key,charsmax(key),"vault:%s",g_StKey[id])

	new box = ARP_BoxMake("Bank storage",at,slots(),"",key)
	if(!box)
	{
		client_print(id,print_chat,"[ARP] Your storage cannot be opened now. Try again in a moment.")
		return 1
	}

	g_Box[id] = box
	g_Until[id] = get_gametime() + 3.0
	// the use key and the line under the crosshair look for the containers by their class
	set_pev(box,pev_classname,VAULT_CLASS)

	if(keep_cells())
		box_fill(id,box)
	else
		for(new r,n = ArraySize(g_Rows[id]);r < n;r++)
		{
			ArrayGetArray(g_Rows[id],r,row)
			new item = ARP_ItemByKey(row[R_ITEM])
			if(item < 1)
				continue
			for(new left = row[R_NUM],most = stack_of(item);left > 0;left -= most)
				ARP_BoxSet(box,cell++,item,min(left,most))
		}

	new data[2]
	data[0] = id
	data[1] = box
	ARP_CallEvent("Container_Use",data,2)

	return 1
}

// arp_h9_vault_cells: each stack back on its cell, as far as the counts go, and the rest on the first free cells. g_Cells is what the window shows then, with the
// cells kept for the items this map does not have.
box_fill(id,box)
{
	new row[ROW],cell[CELL],bool:used[VAULT_SLOTS],bool:kept[VAULT_SLOTS],n = slots(),cells = ArraySize(g_Cells[id]),item,num,put
	for(new c;c < cells;c++)
	{
		ArrayGetArray(g_Cells[id],c,cell)
		if(cell[C_AT] >= 0 && cell[C_AT] < n && ARP_ItemByKey(cell[C_ITEM]) < 1)
			kept[cell[C_AT]] = true
	}

	for(new r,rows = ArraySize(g_Rows[id]);r < rows;r++)
	{
		ArrayGetArray(g_Rows[id],r,row)
		item = ARP_ItemByKey(row[R_ITEM])
		if(item < 1)
			continue

		new left = row[R_NUM],most = stack_of(item)
		for(new c;c < cells && left > 0;c++)
		{
			ArrayGetArray(g_Cells[id],c,cell)
			if(cell[C_AT] < 0 || cell[C_AT] >= n || used[cell[C_AT]] || !equal(cell[C_ITEM],row[R_ITEM]))
				continue
			put = min(min(cell[C_NUM],left),most)
			ARP_BoxSet(box,cell[C_AT],item,put)
			used[cell[C_AT]] = true
			left -= put
		}
		// the rest on free cells; on those kept for other items only when no other is free
		for(new pass;pass < 2 && left > 0;pass++)
			for(new c;c < n && left > 0;c++)
			{
				if(used[c] || (kept[c] && !pass))
					continue
				put = min(left,most)
				ARP_BoxSet(box,c,item,put)
				used[c] = true
				left -= put
			}
	}

	for(new c = cells - 1;c >= 0;c--)
	{
		ArrayGetArray(g_Cells[id],c,cell)
		if(ARP_ItemByKey(cell[C_ITEM]) > 0 || (cell[C_AT] >= 0 && cell[C_AT] < n && used[cell[C_AT]]))
			ArrayDeleteItem(g_Cells[id],c)
	}
	for(new c;c < n;c++)
		if(used[c] && ARP_BoxGet(box,c,item,num) && item > 0 && num > 0)
			cell_put(id,c,item,num)
}

public ARP_BoxAsk(id,ent,what,cell,item,boxnum,idnum)
{
	new owner
	for(new p = 1;p <= MAX_PLAYERS && !owner;p++)
		if(ent > 0 && g_Box[p] == ent)
			owner = p
	if(!owner)
		return 0
	if(owner != id || !in_play(id))
		return 1
	if(what == BOX_OPEN)
		return 0

	new name[64],who[72],quoted[132],had,r
	ARP_GetItemKey(item,name,charsmax(name))
	r = row_of(id,name)
	if(r >= 0)
		had = ArrayGetCell(g_Rows[id],r,R_NUM)
	new num = had + ARP_GetUserItemNum(id,item) - idnum
	if(num < 0)
		return 1
	row_set(id,name,num)
	if(keep_cells())
		cell_set(id,cell,name,boxnum)

	if(central())
	{
		// a tenth of a second later, the inventory and the storage in one step
		if(callfunc_begin("H9Central_Save","ARP_H9Central.amxx") == 1)
		{
			callfunc_push_int(id)
			callfunc_end()
		}
		return 0
	}

	st_quote(who,charsmax(who),g_StKey[id])
	st_quote(quoted,charsmax(quoted),name)
	st_begin()
	st_touch(id)
	if(num < 1)
		st_add("DELETE FROM arp_h9_vault WHERE who='%s' AND item='%s';",who,quoted)
	else
		st_add("INSERT OR REPLACE INTO arp_h9_vault (who,item,num) VALUES ('%s','%s',%d);",who,quoted,num)
	if(keep_cells())
		cell_sql(id,who,cell)
	st_item(id,item,idnum)
	st_commit()

	return 0
}

// From one of its cells to another: the counts stay, and the kinds take the order the cells will show them in. arp_h9_vault_cells: both cells are kept and written.
public ARP_BoxMove(id,ent,from,to,num)
{
	new owner
	for(new p = 1;p <= MAX_PLAYERS && !owner;p++)
		if(ent > 0 && g_Box[p] == ent)
			owner = p
	if(!owner)
		return 0
	if(owner != id || !in_play(id))
		return 1

	new fitem,fnum,titem,tnum,item,count,name[64],at
	box_moved(ent,from,to,num,fitem,fnum,titem,tnum)
	for(new c;c < 256 && ARP_BoxGet(ent,c,item,count);c++)
	{
		if(c == from)
		{
			item = fitem
			count = fnum
		}
		else if(c == to)
		{
			item = titem
			count = tnum
		}
		if(item < 1 || count < 1)
			continue

		ARP_GetItemKey(item,name,charsmax(name))
		new r = row_of(id,name)
		if(r < at)
			continue
		if(r > at)
			ArraySwap(g_Rows[id],r,at)
		at++
	}

	if(!keep_cells())
		return 0

	cell_put(id,from,fitem,fnum)
	cell_put(id,to,titem,tnum)
	if(central())
	{
		if(callfunc_begin("H9Central_Save","ARP_H9Central.amxx") == 1)
		{
			callfunc_push_int(id)
			callfunc_end()
		}
		return 0
	}

	new who[72]
	st_quote(who,charsmax(who),g_StKey[id])
	st_begin()
	st_touch(id)
	cell_sql(id,who,from)
	cell_sql(id,who,to)
	st_commit()

	return 0
}

// A game without the inventory window: one menu of what is in it and what the player has
public ARP_BoxMenu(id,ent)
{
	if(id < 1 || id > MAX_PLAYERS || ent < 1 || g_Box[id] != ent)
		return

	g_Until[id] = get_gametime() + 60.0
	new m = menu_create("Bank storage^nTake out, or put in","MenuDone"),text[64],info[16],name[33],item,num
	for(new c;c < 256 && ARP_BoxGet(ent,c,item,num);c++)
	{
		if(item < 1 || num < 1)
			continue
		ARP_GetItemName(item,name,32)
		formatex(text,charsmax(text),"Take %s x %d",name,num)
		formatex(info,charsmax(info),"t %d",c)
		menu_additem(m,text,info)
	}
	for(new i = 1;ARP_ValidItemId(i);i++)
	{
		num = ARP_GetUserItemNum(id,i)
		if(num < 1)
			continue
		ARP_GetItemName(i,name,32)
		formatex(text,charsmax(text),"Put in %s x %d",name,num)
		formatex(info,charsmax(info),"p %d",i)
		menu_additem(m,text,info)
	}
	menu_display(id,m)
}

public MenuDone(id,m,row)
{
	new info[16],name[4],acc,call
	if(row >= 0)
		menu_item_getinfo(m,row,acc,info,charsmax(info),name,charsmax(name),call)
	menu_destroy(m)
	if(!g_Box[id])
		return PLUGIN_HANDLED
	if(row < 0 || !is_user_alive(id))
	{
		box_free(id)
		return PLUGIN_HANDLED
	}

	// ARP_Inventory checks how far away he is, and asks ARP_BoxAsk above
	new what = str_to_num(info[2]),item,num
	if(info[0] == 't')
	{
		ARP_BoxGet(g_Box[id],what,item,num)
		if(num > 0)
			ARP_BoxTake(id,g_Box[id],what,num)
	}
	else
		ARP_BoxPut(id,g_Box[id],what,ARP_GetUserItemNum(id,what))
	ARP_BoxMenu(id,g_Box[id])

	return PLUGIN_HANDLED
}

public Tick()
{
	if(!g_Up)
		return

	new Float:now = get_gametime(),seconds = get_systime(),bool:books = central()
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(g_Box[id])
		{
			if(!is_user_alive(id))
				box_free(id)
			else if(ARP_BoxUsers(g_Box[id]))
				g_Until[id] = now + 1.0
			else if(now > g_Until[id])
				box_free(id)
		}
		// a read that failed, or a map that goes on without the central database
		if(!books && g_Db && !g_Have[id] && seconds >= g_Next[id] && is_user_connected(id) && !is_user_bot(id) && ARP_PlayerReady(id))
			read_local(id)
	}

	retry()
}

// ---------------------------------------------------------------------------------------------------------------------- the players

// Not when he leaves: the core and the central database save him after that
public client_putinserver(id)
{
	forget(id)
	st_gone(id)
}

public client_disconnected(id)
{
	box_free(id)
	if(g_Again[id] && g_Have[id] && g_StKnown[id] && !central())
		write_local(id)
}

public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(g_Up && id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) && !central())
		read_local(id)

	return PLUGIN_CONTINUE
}

public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	if(g_Db && Data[0] >= 1 && Data[0] <= MAX_PLAYERS && !central())
		st_saving(Data[0])

	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- ARP_H9Central (callfunc)

// The character is not in play here any more
public H9Vault_Off(id)
	forget(id)

// What its container holds, one item at a time, and then that this was all
public H9Vault_Put(id,const item[],num)
	row_set(id,item,num)

public H9Vault_On(id)
	g_Have[id] = true

// How many kinds are in it; -1: not known here, and the container is left as it is
public H9Vault_Count(id)
	return g_Have[id] ? ArraySize(g_Rows[id]) : -1

public H9Vault_At(id,r,item[],len)
{
	new row[ROW]
	if(r < 0 || r >= ArraySize(g_Rows[id]))
		return 0
	ArrayGetArray(g_Rows[id],r,row)
	copy(item,len,row[R_ITEM])

	return row[R_NUM]
}

// Where its stacks lie (arp_h9_vault_cells), one cell at a time after H9Vault_Put
public H9Vault_Cell(id,at,const item[],num)
	if(keep_cells() && at >= 0 && at < 256)
		cell_set(id,at,item,num)

// How many cells are kept; -1: none are kept here, and the central database leaves its own as they are
public H9Vault_Cells(id)
	return g_Have[id] && keep_cells() ? ArraySize(g_Cells[id]) : -1

public H9Vault_CellAt(id,c,&at,item[],len)
{
	new cell[CELL]
	if(c < 0 || c >= ArraySize(g_Cells[id]))
		return 0
	ArrayGetArray(g_Cells[id],c,cell)
	copy(item,len,cell[C_ITEM])
	at = cell[C_AT]

	return cell[C_NUM]
}

public CmdList()
{
	new row[ROW],cell[CELL],name[33]
	server_print("vault: up %d, table %d, central %d, cells kept %d, waiting writes %d",g_Up,g_Db,central(),keep_cells(),g_StOut)
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue
		get_user_name(id,name,32)
		server_print("VAULT #%d %s: known %d, container %d, kinds %d, cells %d",id,name,g_Have[id],g_Box[id],ArraySize(g_Rows[id]),ArraySize(g_Cells[id]))
		for(new r,n = ArraySize(g_Rows[id]);r < n;r++)
		{
			ArrayGetArray(g_Rows[id],r,row)
			server_print("  %d x %s",row[R_NUM],row[R_ITEM])
		}
		for(new c,n = ArraySize(g_Cells[id]);c < n;c++)
		{
			ArrayGetArray(g_Cells[id],c,cell)
			server_print("  cell %d: %d x %s",cell[C_AT],cell[C_NUM],cell[C_ITEM])
		}
	}

	return PLUGIN_HANDLED
}
