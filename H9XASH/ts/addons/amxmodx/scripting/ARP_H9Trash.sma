#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_Items>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Box>
#include <ApolloRP_H9Piece>

// H9: ARP_H9Trash -- trash cans and dumpsters are searched with the use key (arp_h9_trash 1; needs ARP_Inventory).
//
// WHERE: every model of the map whose file name has one of the words of g_Words, and the dumpsters that are built into the map (configs/arp/maps/<map>/trash.ini, which
// export-map\trashspots.mjs writes). Nobody sets them by hand.
//
// WHAT IS IN ONE is drawn by chance from configs/arp/trash.ini when it is first searched, and again arp_h9_trash_refill seconds later. arp_h9_trash_empty percent of them have
// nothing. Things can be taken out, not put in.
// The contents are in memory alone: after a map change every can is full again.
//
// A map has more cans than there are containers, so a can has one only while somebody looks into it. The core asks H9Trash_At what a player looks at (the notice on his screen) and
// H9Trash_Open for the container when he presses the use key.

#define CANS 512
#define CELLS 6
#define KINDS 64
#define REACH 90.0

enum _:KIND { K_ITEM, K_PCT, K_FROM, K_TO }

new const g_Words[][] = {"trash","garbage","rubbish","dumpst","litter"}
new const g_Junk[][][] =
{
	{"Empty Can","A crushed drink can. A scrap dealer buys it."},
	{"Broken Bottle","The neck of a bottle. A scrap dealer buys it."},
	{"Old Newspaper","Last month's news. A scrap dealer buys it."},
	{"Dirty Rag","It was a shirt once. A scrap dealer buys it."},
	{"Rotten Food","Nobody should eat this. A scrap dealer buys it."},
	{"Dead Battery","It has no charge left. A scrap dealer buys it."}
}
new const g_Sounds[][] = {"h9/trash/rummage1.wav","h9/trash/rummage2.wav","h9/trash/rummage3.wav"}

new p_On
new p_Refill
new p_Empty

new g_Num
new Float:g_At[CANS][3]
new g_Name[CANS][24]
new Float:g_Deep[CANS]                   // how far behind its side the place may lie
new g_Item[CANS][CELLS]
new g_Count[CANS][CELLS]
new Float:g_Full[CANS]                   // when it is filled again
new g_Ent[CANS]                          // its container, while somebody looks into it
new Float:g_Since[CANS]
new Float:g_Noise[CANS]
new g_Open                               // how many have one

new g_KindName[KINDS][33]
new g_Kind[KINDS][KIND]
new g_Kinds
new bool:g_Heard
new bool:g_Found

public plugin_natives()
{
	set_module_filter("ModuleFilter")
	set_native_filter("NativeFilter")
}

public ModuleFilter(const library[])
	return equal(library,"arp_inventory") ? PLUGIN_HANDLED : PLUGIN_CONTINUE

// without ARP_H9PiecePay nobody is paid for searching (h9_piece_work asks only when it runs)
public NativeFilter(const name[],index,trap)
	return (!trap && (equal(name,"ARP_Box",7) || equal(name,"ARP_H9AddEarned"))) ? PLUGIN_HANDLED : PLUGIN_CONTINUE

public plugin_precache()
{
	if(!h9_cfg_num("arp_h9_trash",0))
		return

	new path[96]
	g_Heard = true
	for(new i;i < sizeof g_Sounds;i++)
	{
		formatex(path,charsmax(path),"sound/%s",g_Sounds[i])
		if(!file_exists(path,true))
			g_Heard = false
	}
	for(new i;i < sizeof g_Sounds && g_Heard;i++)
		precache_sound(g_Sounds[i])
}

public plugin_init()
{
	register_plugin("ARP - H9 Trash","1.0","HAVOC 9")
	p_On = register_cvar("arp_h9_trash","0")
	p_Refill = register_cvar("arp_h9_trash_refill","900")
	p_Empty = register_cvar("arp_h9_trash_empty","45")
	register_srvcmd("arp_h9_trash_list","CmdList")
	set_task(0.5,"Tick",0,"",0,"b")
}

// The items do nothing by themselves: a scrap dealer buys them
public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_trash",0))
		return

	ARP_RegisterItem("Scrap Metal","_Scrap","Bent metal from the trash. A scrap dealer buys it.",0)
	ARP_RegisterItem("Waste Oil","_Scrap","A can of dirty oil. A scrap dealer buys it.",0)
	for(new i;i < sizeof g_Junk;i++)
		ARP_RegisterItem(g_Junk[i][0],"_Scrap",g_Junk[i][1],0)
}

public _Scrap(id,ItemId)
	client_print(id,print_chat,"[ARP] A scrap dealer buys this.")

// ---------------------------------------------------------------------------------------------------------------------- the cans of this map

bool:can_add(const Float:at[3],const name[],Float:deep)
{
	if(g_Num >= CANS)
		return false

	g_At[g_Num][0] = at[0]
	g_At[g_Num][1] = at[1]
	g_At[g_Num][2] = at[2]
	g_Deep[g_Num] = deep
	copy(g_Name[g_Num++],charsmax(g_Name[]),name)
	return true
}

cans_find()
{
	new model[96],Float:at[3],bool:all = true
	for(new ent = MAX_PLAYERS + 1,last = engfunc(EngFunc_NumberOfEntities) + MAX_PLAYERS;ent <= last;ent++)
	{
		if(!pev_valid(ent))
			continue

		pev(ent,pev_model,model,charsmax(model))
		if(containi(model,".mdl") < 0)
			continue

		new slash = 0
		for(new i;model[i];i++)
			if(model[i] == '/' || model[i] == '\')
				slash = i + 1
		for(new i;i < sizeof g_Words;i++)
			if(containi(model[slash],g_Words[i]) >= 0)
			{
				pev(ent,pev_origin,at)
				at[2] += 20.0
				all = can_add(at,"Trash can",16.0) && all
				break
			}
	}

	new path[200],map[64],line[160],name[24],pos[3][16]
	get_configsdir(path,charsmax(path))
	get_mapname(map,charsmax(map))
	format(path,charsmax(path),"%s/arp/maps/%s/trash.ini",path,map)
	new f = fopen(path,"rt")
	while(f && fgets(f,line,charsmax(line)))
	{
		trim(line)
		if(line[0] != '"' || parse(line,name,charsmax(name),pos[0],15,pos[1],15,pos[2],15) < 4)
			continue
		for(new k;k < 3;k++)
			at[k] = str_to_float(pos[k])
		all = can_add(at,name,56.0) && all
	}
	if(f)
		fclose(f)
	if(!all)
		log_amx("[ARP] trash: the map has more than %d cans: the rest is left out",CANS)
}

kinds_read()
{
	new path[200],line[160],part[3][8]
	get_configsdir(path,charsmax(path))
	add(path,charsmax(path),"/arp/trash.ini")
	new f = fopen(path,"rt")
	if(!f)
	{
		log_amx("[ARP] trash: %s is not there: every can is empty",path)
		return
	}
	while(g_Kinds < KINDS && fgets(f,line,charsmax(line)))
	{
		trim(line)
		if(line[0] != '"' || parse(line,g_KindName[g_Kinds],32,part[0],7,part[1],7,part[2],7) < 4)
			continue

		// what this server does not have is left out
		new item = ARP_ItemByKey(g_KindName[g_Kinds])
		if(item < 1)
			continue
		g_Kind[g_Kinds][K_ITEM] = item
		g_Kind[g_Kinds][K_PCT] = str_to_num(part[0])
		g_Kind[g_Kinds][K_FROM] = max(1,str_to_num(part[1]))
		g_Kind[g_Kinds][K_TO] = max(g_Kind[g_Kinds][K_FROM],str_to_num(part[2]))
		g_Kinds++
	}
	fclose(f)
}

// Once the core has its items
bool:ready()
{
	if(g_Found)
		return true
	if(!ARP_ValidItemId(1) || !LibraryExists("arp_inventory",LibType_Library))
		return false

	g_Found = true
	cans_find()
	kinds_read()
	log_amx("[ARP] trash: %d cans and dumpsters, %d kinds of things",g_Num,g_Kinds)
	return true
}

can_fill(c)
{
	new cell
	arrayset(g_Count[c],0,CELLS)
	g_Full[c] = get_gametime() + floatmax(10.0,get_pcvar_float(p_Refill))
	if(random_num(1,100) <= get_pcvar_num(p_Empty))
		return

	for(new k = random_num(0,max(0,g_Kinds - 1)),n;n < g_Kinds && cell < CELLS;n++,k = (k + 1) % g_Kinds)
		if(random_num(1,100) <= g_Kind[k][K_PCT])
		{
			g_Item[c][cell] = g_Kind[k][K_ITEM]
			g_Count[c][cell++] = random_num(g_Kind[k][K_FROM],g_Kind[k][K_TO])
		}
}

bool:can_empty(c)
{
	for(new i;i < CELLS;i++)
		if(g_Count[c][i] > 0)
			return false

	return true
}

can_noise(c)
{
	g_Noise[c] = get_gametime() + random_float(1.5,2.6)
	if(!g_Heard)
		return

	new ent = g_Ent[c]
	if(ent)
		emit_sound(ent,CHAN_BODY,g_Sounds[random_num(0,sizeof g_Sounds - 1)],0.7,ATTN_IDLE,0,random_num(92,108))
}

// ---------------------------------------------------------------------------------------------------------------------- asked by the core

// The can the player looks at, from 1 up, or 0: in reach, near the middle of his view and not behind a wall
can_at(id)
{
	if(!p_On || !get_pcvar_num(p_On) || !ready())
		return 0

	new Float:eye[3],Float:dir[3],Float:to[3],Float:len,Float:dot,Float:best = 0.86,found
	pev(id,pev_origin,eye)
	pev(id,pev_view_ofs,to)
	for(new k;k < 3;k++)
		eye[k] += to[k]
	pev(id,pev_v_angle,to)
	angle_vector(to,ANGLEVECTOR_FORWARD,dir)

	for(new c;c < g_Num;c++)
	{
		for(new k;k < 3;k++)
			to[k] = g_At[c][k] - eye[k]
		if(floatabs(to[0]) > REACH || floatabs(to[1]) > REACH || floatabs(to[2]) > REACH)
			continue
		len = vector_length(to)
		if(len < 1.0 || len > REACH)
			continue
		dot = (to[0] * dir[0] + to[1] * dir[1] + to[2] * dir[2]) / len
		if(dot > best && can_seen(id,eye,g_At[c],len,g_Deep[c]))
		{
			best = dot
			found = c + 1
		}
	}

	return found
}

// The trash in a dumpster lies behind its side
bool:can_seen(id,const Float:eye[3],const Float:at[3],Float:len,Float:deep)
{
	new Float:part
	engfunc(EngFunc_TraceLine,eye,at,IGNORE_MONSTERS,id,0)
	get_tr2(0,TR_flFraction,part)
	return (1.0 - part) * len < deep
}

public H9Trash_At(id,name[],len)
{
	new c = can_at(id)
	if(c)
		copy(name,len,g_Name[c - 1])

	return c
}

// The use key: the can's container for the core to open, 0: he looks at no can, -1: he was told why not
public H9Trash_Open(id)
{
	new c = can_at(id) - 1
	if(c < 0)
		return 0
	if(g_Ent[c])
		return g_Ent[c]

	if(get_gametime() >= g_Full[c])
		can_fill(c)

	new key[24]
	formatex(key,charsmax(key),"trash:%d",c)
	g_Ent[c] = ARP_BoxMake(g_Name[c],g_At[c],CELLS,"",key)
	if(!g_Ent[c])
	{
		client_print(id,print_chat,"[ARP] You cannot search this now.")
		return -1
	}

	g_Open++
	g_Since[c] = get_gametime()
	for(new i;i < CELLS;i++)
		if(g_Count[c][i] > 0)
			ARP_BoxSet(g_Ent[c],i,g_Item[c][i],g_Count[c][i])
	can_noise(c)

	if(can_empty(c))
	{
		client_print(id,print_chat,"[ARP] It is empty.")
		return -1
	}
	return g_Ent[c]
}

// ---------------------------------------------------------------------------------------------------------------------- while it is searched

can_of(ent)
{
	for(new c;c < g_Num && ent > 0 && g_Open;c++)
		if(g_Ent[c] == ent)
			return c

	return -1
}

public ARP_BoxAsk(id,ent,what,cell,item,boxnum,idnum)
{
	new c = can_of(ent)
	if(c < 0 || what == BOX_OPEN)
		return 0
	if(what == BOX_PUT)
	{
		client_print(id,print_chat,"[ARP] You can only take things out of the trash.")
		return 1
	}

	if(cell >= 0 && cell < CELLS)
	{
		// what he takes out is work: a job paid by work is paid for each thing found (ARP_H9PiecePay, "trash")
		if(what == BOX_TAKE && g_Count[c][cell] > boxnum)
			h9_piece_work(id,g_Count[c][cell] - boxnum,"trash")
		g_Count[c][cell] = boxnum
	}
	return 0
}

// From one of its cells to another
public ARP_BoxMove(id,ent,from,to,num)
{
	new c = can_of(ent)
	if(c < 0 || from < 0 || from >= CELLS || to < 0 || to >= CELLS)
		return 0

	new fitem,fnum,titem,tnum
	box_moved(ent,from,to,num,fitem,fnum,titem,tnum)
	g_Item[c][from] = fitem
	g_Count[c][from] = fnum
	g_Item[c][to] = titem
	g_Count[c][to] = tnum

	return 0
}

// A game without the window: he takes what he has room for
public ARP_BoxMenu(id,ent)
{
	new c = can_of(ent),line[160],name[33],len
	if(c < 0)
		return

	for(new i,n;i < CELLS;i++)
	{
		if(g_Count[c][i] < 1)
			continue
		ARP_GetItemName(g_Item[c][i],name,charsmax(name))
		if((n = ARP_BoxTake(id,ent,i,g_Count[c][i])) > 0)
			len += formatex(line[len],charsmax(line) - len,"%s%s x%d",len ? ", " : "",name,n)
	}
	client_print(id,print_chat,len ? "[ARP] You found: %s." : "[ARP] You have no room for what is in it.%s",line)
}

public Tick()
{
	if(!g_Open)
		return

	new Float:now = get_gametime()
	for(new c;c < g_Num;c++)
	{
		if(!g_Ent[c])
			continue
		if(ARP_BoxUsers(g_Ent[c]))
		{
			if(now >= g_Noise[c])
				can_noise(c)
		}
		else if(now > g_Since[c] + 2.5)
		{
			ARP_BoxFree(g_Ent[c])
			g_Ent[c] = 0
			g_Open--
		}
	}
}

// arp_h9_trash_list: the cans of this map, and what is in the ones that were searched
public CmdList()
{
	if(!ready())
	{
		server_print("trash: not running")
		return PLUGIN_HANDLED
	}

	new line[200],name[33],len
	for(new c;c < g_Num;c++)
	{
		len = 0
		line[0] = 0
		for(new i;i < CELLS;i++)
			if(g_Count[c][i] > 0)
			{
				ARP_GetItemName(g_Item[c][i],name,charsmax(name))
				len += formatex(line[len],charsmax(line) - len," %s=%d;",name,g_Count[c][i])
			}
		server_print("CAN %d ent=%d at %d %d %d %s%s",c,g_Ent[c],floatround(g_At[c][0]),floatround(g_At[c][1]),floatround(g_At[c][2]),g_Name[c],line)
	}
	server_print("trash: %d cans, %d kinds, %d searched now",g_Num,g_Kinds,g_Open)
	return PLUGIN_HANDLED
}
