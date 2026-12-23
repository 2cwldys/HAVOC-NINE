// the menus of menu_create as panels (ApolloRP_VGui.inc)
#define ARPVGUI_PAGED

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <sqlx>
#include <ApolloRP>
#include <ApolloRP_Items>
#include <ApolloRP_Player>
#include <ApolloRP_SQL>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_VGui>
#include <ApolloRP_H9Box>
#include <ApolloRP_H9Wanted>
#include <ApolloRP_H9Treasury>
#include <h9_sphere>

// H9: ARP_H9Stalls -- market stalls that players run (arp_h9_stalls 1; needs ARP_Inventory). docs\ARP_STALLS.txt is the guide, for players and for admins.
//
// A STALL is an item, "Market Stall", made at a Crafting Bench (configs\arp\crafting_craft.ini). Used in a market of the map (configs\arp\maps\<map>\stalls.ini: boxes and
// spots, each with the town whose treasury takes the tax) it stands there for good, one for each character. Its owner puts things in it at prices he chooses and names it;
// anybody else presses E on it and buys. The money goes into the owner's bank, less the stall tax that goes to the town's treasury (ARP_PropertyTax, H9Tax_Credit): the per cent
// the town's holder set (ARP_H9Treasury, H9Treasury_Rate, docs\ARP_TREASURY.txt), else arp_h9_stalls_tax. Nobody can damage a stall. Police (ApolloRP_H9Wanted.inc, h9_is_law) can look it over and seize what is contraband (ARP_H9Wanted, H9Law_Contraband).
// An admin who presses E on one can pick it up (all that is in it goes to its owner, when he is here, or to the admin) or destroy it.
//
// THE THINGS IN IT lie in the cells of a container of ARP_Inventory (ApolloRP_H9Box.inc), which its owner sees beside his inventory and fills by dragging. This plugin keeps
// what each cell holds and its price, and is asked before anything moves (ARP_BoxAsk); moves inside it are refused, so a price stays with its cell. A game without the
// window has menus for all of it.
//
// WHERE THEY ARE KEPT: the tables arp_h9_stalls and arp_h9_stall_items of ARP's database, or on a central server HAVOC 9's (h9web arpstalls.js), the same on every such
// server. There every change is an op that goes with the player's save (ARP_H9Central, H9Central_Op): the items and the money change places with the stall in one step,
// and a refusal is undone here (H9Stall_Answer). A sale to an owner who is not on this server is owed to him by the database (arp_owed) and is in his bank when his
// character is loaded next; one who is here is paid at once.
//
// THE MODEL is the Crafting Bench's (arp_h9_stalls_model) until a stall has its own.

public plugin_natives()
{
	set_module_filter("ModuleFilter")
	set_native_filter("NativeFilter")
}

public ModuleFilter(const library[])
	return equal(library,"arp_inventory") ? PLUGIN_HANDLED : PLUGIN_CONTINUE

public NativeFilter(const name[],index,trap)
	return (!trap && equal(name,"ARP_Box",7)) ? PLUGIN_HANDLED : PLUGIN_CONTINUE

#define STALLS 32
#define CELLS 24                     // as h9web's arpstalls.js
#define AREAS 32
#define PRICE_MAX 100000000
#define SUM_MAX 2000000000
// the markets shown to a player who carries a Market Stall (marks_make): an animated mark over each, its edge glowing on the floor
#define MARK_SPR "sprites/h9_stall_mark.spr"   // modelling\arpicons\make_stall_sprites.py
#define EDGE_SPR "sprites/h9_stall_edge.spr"
#define MARK_FRAMES 16
#define MARK_UP 96.0                 // the mark's middle over the market's floor
#define EDGES 24                     // beams on one market's edge at most
#define EDGE_STEP 320.0              // the longest beam: where the floor rises or falls they follow it
#define FX_MAGIC 0x48395354          // pev iuser2 of the marks and the edges

enum { BOOKS_WAIT, BOOKS_LOCAL, BOOKS_CENTRAL }
enum { ASK_NONE, ASK_PUT, ASK_TAKE, ASK_NAME, ASK_PRICE, ASK_STOCK, ASK_UNSTOCK, ASK_BUY, ASK_SEIZE }
enum { TYPE_NONE, TYPE_PRICE, TYPE_NAME }

new const ST_CLASS[] = "arp_h9_stall"
#define ST_MAGIC 0x5354414C

new p_On
new p_Own
new p_Most
new p_Apart
new p_Reach
new p_Tax

new g_Map[64]
new g_Model[64]
new bool:g_HasModel
new g_Item                           // the item Market Stall
new g_Books
new g_NextNum = 1

// the markets of this map: boxes that a player must stand in, each with its town
new g_Areas
new Float:g_ALo[AREAS][3]
new Float:g_AHi[AREAS][3]
new g_ATown[AREAS][12]
new g_SprMark,g_SprEdge              // their precache: 0, not on disk
new g_FxLo,g_FxHi                    // the entity numbers the marks and edges lie between (0: none)
new g_AMark[AREAS]
new g_MarkFrame
new bool:g_ShowTo[MAX_PLAYERS + 1]   // he carries a Market Stall: he sees the markets

// the stalls of this map
new bool:g_SOn[STALLS]
new g_SNum[STALLS]                   // its number in the books
new Float:g_SAt[STALLS][3]           // the middle of its underside
new g_SYaw[STALLS]
new g_SOwner[STALLS][36]             // the owner's character key
new g_SOName[STALLS][33]             // ... and name
new g_STitle[STALLS][33]             // the stall's own name
new g_STown[STALLS][12]              // whose treasury takes the tax
new g_SRev[STALLS]                   // the central books' count of its changes
new g_SEnt[STALLS]                   // what is seen
new g_SBox[STALLS]                   // ARP_Inventory's container
new bool:g_SSeen[STALLS]             // while the central list comes in
new bool:g_SKeep[STALLS]             // ... and its rev has not changed: its cells stay as they are
new g_CItem[STALLS][CELLS]           // the item of a cell, 0 one this map does not have (g_CName says which)
new g_CName[STALLS][CELLS][33]
new g_CNum[STALLS][CELLS]
new g_CPrice[STALLS][CELLS]          // 0: not for sale

// a player
new g_Ask[MAX_PLAYERS + 1]           // what he asked of the central books (ASK_...)
new g_AskS[MAX_PLAYERS + 1]          // ... about this stall (its number)
new g_AskCell[MAX_PLAYERS + 1]
new g_AskItem[MAX_PLAYERS + 1]
new g_AskNum[MAX_PLAYERS + 1]
new g_AskDue[MAX_PLAYERS + 1]        // a purchase: what its owner gets
new g_AskTax[MAX_PLAYERS + 1]
new g_AskTown[MAX_PLAYERS + 1][12]
new g_AskOwner[MAX_PLAYERS + 1][36]
new g_Give[MAX_PLAYERS + 1][CELLS + 1]   // a pick-up: what went into his items
new g_GiveN[MAX_PLAYERS + 1][CELLS + 1]
new g_Gives[MAX_PLAYERS + 1]
new g_Typing[MAX_PLAYERS + 1]        // TYPE_...
new g_TypeS[MAX_PLAYERS + 1]         // the stall's number
new g_TypeCell[MAX_PLAYERS + 1]
new g_Asker                          // the admin who destroyed one last

public plugin_precache()
{
	get_mapname(g_Map,charsmax(g_Map))
	arpvgui_precache()

	if(!h9_cfg_num("arp_h9_stalls",0))
		return

	copy(g_Model,charsmax(g_Model),"models/arp/craftbench.mdl")
	h9_cfg_text("arp_h9_stalls_model",g_Model,charsmax(g_Model))
	if(file_exists(MARK_SPR,true))
		g_SprMark = engfunc(EngFunc_PrecacheModel,MARK_SPR)
	if(file_exists(EDGE_SPR,true))
		g_SprEdge = engfunc(EngFunc_PrecacheModel,EDGE_SPR)
	g_HasModel = bool:file_exists(g_Model,true)
	if(g_HasModel)
		engfunc(EngFunc_PrecacheModel,g_Model)
	else
		log_amx("[ARP] stalls: %s is missing: no stall can stand",g_Model)
}

public plugin_init()
{
	register_plugin("ARP - H9 Stalls","1.0","HAVOC 9")
	arpvgui_init("arpstall")

	// 1: market stalls. 0: none are made, stand or sell (stock ARP)
	p_On = register_cvar("arp_h9_stalls","0")
	// stalls of one character (on every map together), stalls on a map, and the units between two
	p_Own = register_cvar("arp_h9_stalls_own","1")
	p_Most = register_cvar("arp_h9_stalls_map","24")
	p_Apart = register_cvar("arp_h9_stalls_apart","96")
	// how near a player has to be to use one
	p_Reach = register_cvar("arp_h9_stalls_reach","110")
	// percent of each sale that goes to the treasury of the stall's town (ARP_PropertyTax), 0 to 50: where ARP_H9Treasury has no rate of the town's holder (arp_h9_treasury 0, a map
	// without towns), and the rate of a holder whose officers have set none
	p_Tax = register_cvar("arp_h9_stalls_tax","5")
	// what a stall looks like (read as the map loads)
	register_cvar("arp_h9_stalls_model","models/arp/craftbench.mdl")

	register_concmd("arp_h9_stall_list","CmdList",_,"- the market stalls of this map, with their numbers, owners and what is in them")
	register_concmd("arp_h9_stall_remove","CmdRemove",_,"[number] - destroys the stall you look at, or the one with this number, with what is in it")
	register_clcmd("arp_stall_price","CmdTyped")
	register_clcmd("arp_stall_name","CmdTyped")

	set_task(1.0,"BooksTick",0,"",0,"b")
	register_forward(FM_AddToFullPack,"FxFullPack",0)
	set_task(0.5,"FxWho",0,"",0,"b")
	set_task(0.1,"FxFrame",0,"",0,"b")
}

public ARP_Error(const Reason[])
	pause("d")

public ARP_Init()
	ARP_RegisterPlugin("H9 Stalls","1.0","HAVOC 9","Market stalls that players run")

public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_stalls",0))
		return

	g_Item = ARP_RegisterItem("Market Stall","_Stall","Use it in a market to set it down. You fill it with things at your prices; what people buy is paid into your bank.",0)
}

public plugin_cfg()
{
	areas_read()
	marks_make()
}

bool:on()
	return get_pcvar_num(p_On) != 0 && g_Item > 0

// A plugin that is in the list and runs. A call into one that did not load would end the caller's function
// the stall tax of a town, 0 to 50 per cent: its holder's (ARP_H9Treasury), else arp_h9_stalls_tax
stall_tax(const town[])
{
	new pct = h9_treasury_rate(town,H9TR_STALL)

	return clamp(pct >= 0 ? pct : get_pcvar_num(p_Tax),0,50)
}

bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

bool:central_begin(const func[])
	return runs("ARP_H9Central.amxx") && callfunc_begin(func,"ARP_H9Central.amxx") == 1

// ---------------------------------------------------------------------------------------------------------------------- the markets: configs/arp/maps/<map>/stalls.ini

areas_read()
{
	new path[200],line[160],word[8],v[6][16],town[12],fp
	get_configsdir(path,charsmax(path))
	format(path,charsmax(path),"%s/arp/maps/%s/stalls.ini",path,g_Map)
	g_Areas = 0
	if(!(fp = fopen(path,"rt")))
		return

	while(!feof(fp) && g_Areas < AREAS)
	{
		fgets(fp,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '/')
			continue

		town[0] = 0
		for(new i;i < 6;i++)
			v[i][0] = 0
		parse(line,word,charsmax(word),v[0],15,v[1],15,v[2],15,v[3],15,v[4],15,v[5],15,town,charsmax(town))
		new a = g_Areas
		if(equali(word,"box") && v[5][0])
		{
			for(new i;i < 3;i++)
			{
				g_ALo[a][i] = floatmin(str_to_float(v[i]),str_to_float(v[i + 3]))
				g_AHi[a][i] = floatmax(str_to_float(v[i]),str_to_float(v[i + 3]))
			}
		}
		else if(equali(word,"spot") && v[3][0])
		{
			// spot x y z radius [town]: the town is the fifth word
			copy(town,charsmax(town),v[4])
			new Float:r = floatclamp(str_to_float(v[3]),16.0,2048.0)
			for(new i;i < 3;i++)
			{
				g_ALo[a][i] = str_to_float(v[i]) - r
				g_AHi[a][i] = str_to_float(v[i]) + r
			}
		}
		else
		{
			log_amx("[ARP] stalls: a line of %s is not understood: %s",path,line)
			continue
		}
		strtolower(town)
		copy(g_ATown[a],charsmax(g_ATown[]),town[0] ? town : "all")
		g_Areas++
	}
	fclose(fp)
}

// the market he stands in, -1 none
area_at(const Float:at[3])
{
	for(new a;a < g_Areas;a++)
		if(at[0] >= g_ALo[a][0] && at[0] <= g_AHi[a][0] && at[1] >= g_ALo[a][1] && at[1] <= g_AHi[a][1] && at[2] >= g_ALo[a][2] && at[2] <= g_AHi[a][2])
			return a

	return -1
}

// ---------------------------------------------------------------------------------------------------------------------- the markets, seen

// The floor under a point of a market: from the top of its box down to well under its bottom. The bottom's own height when nothing is hit
Float:floor_at(a,Float:x,Float:y)
{
	new Float:from[3],Float:to[3],Float:end[3],Float:frac,tr = create_tr2()
	from[0] = x
	from[1] = y
	from[2] = g_AHi[a][2]
	to[0] = x
	to[1] = y
	to[2] = g_ALo[a][2] - 160.0
	engfunc(EngFunc_TraceLine,from,to,IGNORE_MONSTERS,0,tr)
	get_tr2(tr,TR_flFraction,frac)
	get_tr2(tr,TR_vecEndPos,end)
	free_tr2(tr)
	return frac < 1.0 ? end[2] : g_ALo[a][2] - 36.0
}

fx_new(const cls[])
{
	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!pev_valid(ent))
		return 0
	set_pev(ent,pev_classname,cls)
	set_pev(ent,pev_iuser2,FX_MAGIC)
	set_pev(ent,pev_solid,SOLID_NOT)
	set_pev(ent,pev_movetype,MOVETYPE_NONE)
	if(!g_FxLo || ent < g_FxLo)
		g_FxLo = ent
	if(ent > g_FxHi)
		g_FxHi = ent
	return ent
}

// One beam of a market's edge from p to q: an entity the game draws as a beam (FL_CUSTOMENTITY, BEAM_POINTS) that scrolls its dashes along
edge_new(const Float:p[3],const Float:q[3])
{
	new ent = fx_new("arp_h9_stall_edge")
	if(!ent)
		return
	engfunc(EngFunc_SetModel,ent,EDGE_SPR)
	set_pev(ent,pev_flags,pev(ent,pev_flags) | FL_CUSTOMENTITY)
	set_pev(ent,pev_rendermode,0)            // BEAM_POINTS, no flags: from origin to angles
	engfunc(EngFunc_SetOrigin,ent,p)
	set_pev(ent,pev_angles,q)
	set_pev(ent,pev_scale,40.0)              // its width: 4 units (sent in tenths)
	set_pev(ent,pev_animtime,6.0)            // the dashes scroll 0.6 of the texture a second, 60 units (sent in tenths)
	set_pev(ent,pev_renderamt,210.0)
	set_pev(ent,pev_rendercolor,Float:{255.0,255.0,255.0})
	set_pev(ent,pev_body,0)                  // no noise
	set_pev(ent,pev_frame,0.0)
	// its box holds both ends, so that it is sent wherever either is in sight
	new Float:lo[3],Float:hi[3]
	for(new i;i < 3;i++)
	{
		lo[i] = floatmin(p[i],q[i]) - p[i] - 8.0
		hi[i] = floatmax(p[i],q[i]) - p[i] + 8.0
	}
	engfunc(EngFunc_SetSize,ent,lo,hi)
}

// As the map loads: the mark over each market and its edge on the floor, seen by nobody until FxWho says who carries a stall
marks_make()
{
	// the switch from the file: arp.cfg may not have run yet as the map loads
	if(!h9_cfg_num("arp_h9_stalls",0) || !g_SprMark || !g_SprEdge)
		return

	for(new a;a < g_Areas;a++)
	{
		new Float:cx = (g_ALo[a][0] + g_AHi[a][0]) / 2.0,Float:cy = (g_ALo[a][1] + g_AHi[a][1]) / 2.0,Float:at[3]
		at[0] = cx
		at[1] = cy
		at[2] = floor_at(a,cx,cy) + MARK_UP
		new m = fx_new("arp_h9_stall_mark")
		if(m)
		{
			engfunc(EngFunc_SetModel,m,MARK_SPR)
			engfunc(EngFunc_SetOrigin,m,at)
			engfunc(EngFunc_SetSize,m,Float:{-32.0,-32.0,-32.0},Float:{32.0,32.0,32.0})
			set_pev(m,pev_rendermode,kRenderTransAdd)
			set_pev(m,pev_renderamt,230.0)
			set_pev(m,pev_scale,0.9)
			set_pev(m,pev_frame,0.0)
			g_AMark[a] = m
		}

		// the edge: its four sides cut into beams no longer than EDGE_STEP, and fewer than EDGES in all, each end on the floor
		new Float:cx4[5],Float:cy4[5]
		cx4[0] = g_ALo[a][0]; cy4[0] = g_ALo[a][1]
		cx4[1] = g_AHi[a][0]; cy4[1] = g_ALo[a][1]
		cx4[2] = g_AHi[a][0]; cy4[2] = g_AHi[a][1]
		cx4[3] = g_ALo[a][0]; cy4[3] = g_AHi[a][1]
		cx4[4] = cx4[0]; cy4[4] = cy4[0]
		new Float:around = 2.0 * ((g_AHi[a][0] - g_ALo[a][0]) + (g_AHi[a][1] - g_ALo[a][1]))
		new Float:step = floatmax(EDGE_STEP,around / float(EDGES - 4))
		for(new k;k < 4;k++)
		{
			new Float:len = floatsqroot((cx4[k + 1] - cx4[k]) * (cx4[k + 1] - cx4[k]) + (cy4[k + 1] - cy4[k]) * (cy4[k + 1] - cy4[k]))
			new n = max(1,floatround(len / step,floatround_ceil)),Float:p[3],Float:q[3]
			p[0] = cx4[k]
			p[1] = cy4[k]
			p[2] = floor_at(a,p[0],p[1]) + 3.0
			for(new j = 1;j <= n;j++)
			{
				new Float:t = float(j) / float(n)
				q[0] = cx4[k] + (cx4[k + 1] - cx4[k]) * t
				q[1] = cy4[k] + (cy4[k + 1] - cy4[k]) * t
				q[2] = floor_at(a,q[0],q[1]) + 3.0
				edge_new(p,q)
				p = q
			}
		}
	}
	log_amx("[ARP] stalls: %d markets shown to stall carriers",g_Areas)
}

// Who sees the markets: a player who carries a Market Stall, while stalls are on
public FxWho()
{
	new bool:on_ = on()
	for(new id = 1;id <= MAX_PLAYERS;id++)
		g_ShowTo[id] = on_ && is_user_connected(id) && !is_user_bot(id) && ARP_GetUserItemNum(id,g_Item) > 0
}

// The marks turn their frames, while somebody sees them
public FxFrame()
{
	if(!g_FxLo)
		return
	new bool:any
	for(new id = 1;id <= MAX_PLAYERS && !any;id++)
		any = g_ShowTo[id]
	if(!any)
		return
	g_MarkFrame = (g_MarkFrame + 1) % MARK_FRAMES
	for(new a;a < g_Areas;a++)
		if(g_AMark[a] && pev_valid(g_AMark[a]))
			set_pev(g_AMark[a],pev_frame,float(g_MarkFrame))
}

// A mark or an edge goes only to a player who sees the markets
public FxFullPack(es,e,ent,host,hostflags,player,pSet)
{
	if(player || ent < g_FxLo || ent > g_FxHi || !g_FxLo || host < 1 || host > MAX_PLAYERS || g_ShowTo[host])
		return FMRES_IGNORED
	if(!pev_valid(ent) || pev(ent,pev_iuser2) != FX_MAGIC)
		return FMRES_IGNORED
	forward_return(FMV_CELL,0)
	return FMRES_SUPERCEDE
}

// ---------------------------------------------------------------------------------------------------------------------- the stalls

stall_of(ent)
{
	if(ent <= MaxClients || !pev_valid(ent))
		return -1
	for(new s;s < STALLS;s++)
		if(g_SOn[s] && (g_SEnt[s] == ent || g_SBox[s] == ent))
			return s

	return -1
}

by_num(num)
{
	for(new s;s < STALLS;s++)
		if(g_SOn[s] && g_SNum[s] == num)
			return s

	return -1
}

stalls()
{
	new n
	for(new s;s < STALLS;s++)
		if(g_SOn[s])
			n++

	return n
}

bool:owns(id,s)
{
	new key[36]
	ARP_GetUserKey(id,key,charsmax(key))

	return g_SOwner[s][0] && equal(key,g_SOwner[s])
}

// its owner, when he plays here; 0 when not
owner_here(const key[])
{
	new k[36]
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && ARP_PlayerReady(id))
		{
			ARP_GetUserKey(id,k,charsmax(k))
			if(equal(k,key))
				return id
		}

	return 0
}

// how far he is from its box
Float:away(id,s)
{
	new Float:at[3],Float:d,Float:half[2]
	pev(id,pev_origin,at)
	half[0] = g_SYaw[s] % 180 ? 30.0 : 15.0
	half[1] = g_SYaw[s] % 180 ? 15.0 : 30.0
	for(new i;i < 2;i++)
	{
		new Float:off = floatmax(floatabs(at[i] - g_SAt[s][i]) - half[i],0.0)
		d += off * off
	}

	return floatsqroot(d) + floatmax(floatabs(at[2] - 36.0 - g_SAt[s][2]) - 40.0,0.0)
}

bool:near(id,s)
	return is_user_alive(id) && away(id,s) <= get_pcvar_float(p_Reach)

// The engine's boxes do not turn: a stall looks along an axis of the map
turned(Float:yaw)
{
	new t = floatround(yaw / 90.0) * 90 % 360

	return t < 0 ? t + 360 : t
}

// what is seen, and the container beside it
ents_make(s)
{
	if(!g_HasModel)
		return

	if(!g_SEnt[s] || !pev_valid(g_SEnt[s]))
	{
		new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
		if(!pev_valid(ent))
			return
		set_pev(ent,pev_classname,ST_CLASS)
		engfunc(EngFunc_SetModel,ent,g_Model)
		set_pev(ent,pev_movetype,MOVETYPE_NONE)
		set_pev(ent,pev_takedamage,DAMAGE_NO)
		set_pev(ent,pev_iuser2,ST_MAGIC)
		g_SEnt[s] = ent
	}
	ent_stand(s)
	box_make(s)
}

ent_stand(s)
{
	new ent = g_SEnt[s],Float:ang[3]
	if(!ent || !pev_valid(ent))
		return

	ang[1] = float(g_SYaw[s])
	if(g_SYaw[s] % 180)
		engfunc(EngFunc_SetSize,ent,Float:{-30.0,-15.0,0.0},Float:{30.0,15.0,38.0})
	else
		engfunc(EngFunc_SetSize,ent,Float:{-15.0,-30.0,0.0},Float:{15.0,30.0,38.0})
	set_pev(ent,pev_solid,SOLID_BBOX)
	set_pev(ent,pev_angles,ang)
	engfunc(EngFunc_SetOrigin,ent,g_SAt[s])
}

// ARP_Inventory's container: over the top of the stall, where the use key finds it
box_make(s)
{
	if(g_SBox[s] || !LibraryExists("arp_inventory",LibType_Library))
		return

	new Float:at[3],key[24],name[33]
	at[0] = g_SAt[s][0]
	at[1] = g_SAt[s][1]
	at[2] = g_SAt[s][2] + 44.0
	formatex(key,charsmax(key),"stall:%d",g_SNum[s])
	copy(name,charsmax(name),g_STitle[s][0] ? g_STitle[s] : "Market Stall")
	g_SBox[s] = ARP_BoxMake(name,at,CELLS,"",key)
	box_fill(s)
}

box_fill(s)
{
	if(!g_SBox[s])
		return
	for(new c;c < CELLS;c++)
		ARP_BoxSet(g_SBox[s],c,g_CItem[s][c],g_CItem[s][c] ? g_CNum[s][c] : 0)
}

box_free(s)
{
	if(g_SBox[s] && LibraryExists("arp_inventory",LibType_Library))
		ARP_BoxFree(g_SBox[s])
	g_SBox[s] = 0
}

stall_new(num,const Float:at[3],yaw,const owner[],const oname[],const title[],const town[])
{
	new s = -1
	for(new i;i < STALLS && s < 0;i++)
		if(!g_SOn[i])
			s = i
	if(s < 0)
		return -1

	g_SOn[s] = true
	g_SNum[s] = num
	for(new i;i < 3;i++)
		g_SAt[s][i] = at[i]
	g_SYaw[s] = yaw
	copy(g_SOwner[s],charsmax(g_SOwner[]),owner)
	copy(g_SOName[s],charsmax(g_SOName[]),oname)
	copy(g_STitle[s],charsmax(g_STitle[]),title)
	copy(g_STown[s],charsmax(g_STown[]),town)
	g_SRev[s] = 0
	g_SEnt[s] = 0
	g_SBox[s] = 0
	g_SSeen[s] = true
	g_SKeep[s] = false
	for(new c;c < CELLS;c++)
		cell_set(s,c,0,"",0,0)

	return s
}

stall_off(s)
{
	box_free(s)
	new ent = g_SEnt[s]
	g_SEnt[s] = 0
	g_SOn[s] = false
	if(ent && pev_valid(ent) && pev(ent,pev_iuser2) == ST_MAGIC)
		engfunc(EngFunc_RemoveEntity,ent)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_TypeS[id] == g_SNum[s])
			g_Typing[id] = TYPE_NONE
}

cell_set(s,c,item,const name[],num,price)
{
	g_CItem[s][c] = num > 0 ? item : 0
	copy(g_CName[s][c],charsmax(g_CName[][]),num > 0 ? name : "")
	g_CNum[s][c] = max(num,0)
	g_CPrice[s][c] = num > 0 ? clamp(price,0,PRICE_MAX) : 0
}

// what a new cell of this item is priced at: what the same item costs on another cell
price_of(s,item)
{
	for(new c;c < CELLS;c++)
		if(g_CNum[s][c] > 0 && g_CItem[s][c] == item && g_CPrice[s][c] > 0)
			return g_CPrice[s][c]

	return 0
}

// whether an item can be sold at a stall: no adventure gear (each copy has its own grade), no ship's deed, nothing whose name a JSON string would have to escape
bool:sellable(item,why[],len)
{
	new key[40],name[33]
	if(ARP_GetItemKey(item,key,charsmax(key)))
	{
		copy(why,len,"Gear of the adventure cannot be sold at a stall.")
		return false
	}
	ARP_GetItemName(item,name,charsmax(name))
	if(item == g_Item || equal(name,"Ship Deed",9) || contain(name,"^"") >= 0 || contain(name,"\") >= 0)
	{
		copy(why,len,"That cannot be sold at a stall.")
		return false
	}

	return true
}

// ---------------------------------------------------------------------------------------------------------------------- the use key: ARP_Inventory asks

public ARP_BoxAsk(id,ent,what,cell,item,boxnum,idnum)
{
	new s = stall_of(ent)
	if(s < 0)
		return 0
	if(!on() || !ARP_PlayerReady(id))
		return 1

	if(what == BOX_OPEN)
	{
		// its owner looks into it; anybody else, and the owner with CTRL+E, gets a menu
		if(owns(id,s) && !(pev(id,pev_button) & IN_DUCK))
			return 0
		set_task(0.05,owns(id,s) ? "OwnerLater" : "StallLater",id + g_SNum[s] * 256)
		return 1
	}

	if(!owns(id,s) || cell < 0 || cell >= CELLS)
		return 1
	if(g_Ask[id])
	{
		ARP_ClientPrint(id,"One moment: the last change to your stall is still being written.")
		return 1
	}

	new name[33],why[64]
	ARP_GetItemName(item,name,charsmax(name))
	if(what == BOX_PUT)
	{
		if(!sellable(item,why,charsmax(why)))
		{
			ARP_ClientPrint(id,"%s",why)
			return 1
		}
		if(g_CNum[s][cell] > 0 && g_CItem[s][cell] != item)
			return 1
		new n = boxnum - g_CNum[s][cell],price = g_CNum[s][cell] > 0 ? g_CPrice[s][cell] : price_of(s,item)
		if(n < 1)
			return 1
		if(g_Books == BOOKS_CENTRAL && !op(id,ASK_STOCK,s,cell,item,n,"^"act^":^"stock^",^"stall^":%d,^"cell^":%d,^"item^":^"%s^",^"num^":%d,^"price^":%d,^"amount^":0",g_SNum[s],cell,name,n,price))
		{
			ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
			return 1
		}
		cell_set(s,cell,item,name,boxnum,price)
		if(g_Books != BOOKS_CENTRAL)
			later(id,s,cell)
		if(!price)
			ARP_ClientPrint(id,"%d %s %s in your stall. Give it a price (CTRL+E on the stall, Prices), or nobody can buy it.",n,name,n == 1 ? "is" : "are")
		return 0
	}

	if(what == BOX_TAKE)
	{
		if(g_CItem[s][cell] != item)
			return 1
		new n = g_CNum[s][cell] - boxnum
		if(n < 1)
			return 1
		if(g_Books == BOOKS_CENTRAL && !op(id,ASK_UNSTOCK,s,cell,item,n,"^"act^":^"unstock^",^"stall^":%d,^"cell^":%d,^"item^":^"%s^",^"num^":%d,^"amount^":0",g_SNum[s],cell,name,n))
		{
			ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
			return 1
		}
		cell_set(s,cell,item,name,boxnum,g_CPrice[s][cell])
		if(g_Books != BOOKS_CENTRAL)
			later(id,s,cell)
		return 0
	}

	return 1
}

// Nothing moves inside a stall: a price stays with its cell
public ARP_BoxMove(id,ent,from,to,num)
	return stall_of(ent) >= 0 ? 1 : 0

// A game without the window: its owner's menu
public ARP_BoxMenu(id,ent)
{
	new s = stall_of(ent)
	if(s >= 0 && owns(id,s))
		menu_owner(id,s)
}

public OwnerLater(task)
{
	new id = task % 256,s = by_num(task / 256)
	if(s >= 0 && is_user_connected(id) && near(id,s))
		menu_owner(id,s)
}

public StallLater(task)
{
	new id = task % 256,s = by_num(task / 256)
	if(s >= 0 && is_user_connected(id) && near(id,s))
		menu_stall(id,s)
}

// this server's books: his items are saved first, the stall's cell after them, once the window's move is done
later(id,s,cell)
{
	new data[3]
	data[0] = id
	data[1] = g_SNum[s]
	data[2] = cell
	set_task(0.1,"LocalWrite",0,data,3)
}

public LocalWrite(const data[])
{
	new id = data[0],s = by_num(data[1])
	if(is_user_connected(id))
		ARP_SaveUser(id)
	if(s >= 0)
		row_cell(s,data[2])
}

// ---------------------------------------------------------------------------------------------------------------------- the menus

line(m,const text[],const fmt[],any:...)
{
	new info[32]
	vformat(info,charsmax(info),fmt,4)
	menu_additem(m,text,info)
}

// a row that only says something: grey, and its key does nothing
note(m,const text[])
	menu_additem(m,text,"-",0,arpvgui_off())

// a buyer's: what is for sale, and for police and admins what they may do
menu_stall(id,s)
{
	new head[80],text[96],n
	formatex(head,charsmax(head),"%s (%s)",g_STitle[s][0] ? g_STitle[s] : "Market Stall",g_SOName[s])
	new m = menu_create(head,"MenuPick")
	for(new c;c < CELLS;c++)
		if(g_CItem[s][c] && g_CNum[s][c] > 0 && g_CPrice[s][c] > 0)
		{
			formatex(text,charsmax(text),"%s (%d) - $%d",g_CName[s][c],g_CNum[s][c],g_CPrice[s][c])
			line(m,text,"B %d %d",g_SNum[s],c)
			n++
		}
	if(!n)
		note(m,"Nothing is for sale here now")
	if(h9_is_law(id) && runs("ARP_H9Wanted.amxx"))
		line(m,"Police: look for contraband","P %d",g_SNum[s])
	if(ARP_AdminAccess(id))
	{
		if(owner_here(g_SOwner[s]))
			line(m,"Admin: pick it up, for its owner","A %d 1",g_SNum[s])
		line(m,"Admin: pick it up, for yourself","A %d 2",g_SNum[s])
		line(m,"Admin: destroy it","A %d 3",g_SNum[s])
	}
	arpvgui_menu_display(id,m,"arpstall.buy",head,"MenuPick")
}

menu_qty(id,s,c)
{
	new const steps[] = {1,5,10,50}
	new head[64],text[64]
	formatex(head,charsmax(head),"%s: $%d each",g_CName[s][c],g_CPrice[s][c])
	new m = menu_create(head,"MenuPick")
	for(new i;i < sizeof steps;i++)
		if(steps[i] < g_CNum[s][c] && g_CPrice[s][c] <= SUM_MAX / steps[i])
		{
			formatex(text,charsmax(text),"Buy %d - $%d",steps[i],steps[i] * g_CPrice[s][c])
			line(m,text,"Q %d %d %d",g_SNum[s],c,steps[i])
		}
	if(g_CPrice[s][c] <= SUM_MAX / g_CNum[s][c])
	{
		formatex(text,charsmax(text),"Buy all %d - $%d",g_CNum[s][c],g_CNum[s][c] * g_CPrice[s][c])
		line(m,text,"Q %d %d %d",g_SNum[s],c,g_CNum[s][c])
	}
	arpvgui_menu_display(id,m,"arpstall.qty",head,"MenuPick")
}

menu_owner(id,s)
{
	new head[48]
	copy(head,charsmax(head),g_STitle[s][0] ? g_STitle[s] : "Your stall")
	new m = menu_create(head,"MenuPick")
	line(m,"Put things in it","O %d 1",g_SNum[s])
	line(m,"Take things out","O %d 2",g_SNum[s])
	line(m,"Prices","O %d 3",g_SNum[s])
	line(m,"Name it","O %d 4",g_SNum[s])
	line(m,"Turn it","O %d 5",g_SNum[s])
	line(m,"Pack it up, with all that is in it","O %d 6",g_SNum[s])
	arpvgui_menu_display(id,m,"arpstall.own",head,"MenuPick")
}

// his items that he may put in
menu_put(id,s)
{
	new m = menu_create("Put in your stall","MenuPick"),text[64],name[33],why[64],n
	for(new item = 1;ARP_ValidItemId(item);item++)
	{
		new num = ARP_GetUserItemNum(id,item)
		if(num < 1 || !sellable(item,why,charsmax(why)))
			continue
		ARP_GetItemName(item,name,charsmax(name))
		formatex(text,charsmax(text),"%s x %d",name,num)
		line(m,text,"I %d %d",g_SNum[s],item)
		n++
	}
	if(!n)
		note(m,"You have nothing that a stall sells")
	arpvgui_menu_display(id,m,"arpstall.put","Put in your stall","MenuPick")
}

// its cells: what = 'T' takes out, 'R' prices, 'S' seizes (only contraband)
menu_cells(id,s,what)
{
	new head[40],text[80],n
	copy(head,charsmax(head),what == 'T' ? "Take out of your stall" : what == 'R' ? "Prices: pick one" : "Contraband: seize it")
	new m = menu_create(head,"MenuPick")
	for(new c;c < CELLS;c++)
	{
		if(g_CNum[s][c] < 1 || (what != 'T' && !g_CItem[s][c]) || (what == 'S' && !contraband(g_CItem[s][c])))
			continue
		if(!g_CItem[s][c])
		{
			formatex(text,charsmax(text),"%s x %d (unknown here)",g_CName[s][c],g_CNum[s][c])
			note(m,text)
			n++
			continue
		}
		if(what == 'R')
			formatex(text,charsmax(text),g_CPrice[s][c] ? "%s x %d - $%d" : "%s x %d (not for sale)",g_CName[s][c],g_CNum[s][c],g_CPrice[s][c])
		else
			formatex(text,charsmax(text),"%s x %d",g_CName[s][c],g_CNum[s][c])
		formatex(head,charsmax(head),"%c %d %d",what,g_SNum[s],c)
		menu_additem(m,text,head)
		n++
	}
	if(!n)
		note(m,what == 'S' ? "No contraband: it is clean" : "It is empty")
	arpvgui_menu_display(id,m,"arpstall.cells",what == 'T' ? "Take out of your stall" : what == 'R' ? "Prices" : "Contraband","MenuPick")
}

menu_sure(id,s)
{
	new m = menu_create("Destroy this stall and all that is in it?","MenuPick")
	line(m,"Yes, destroy it","D %d",g_SNum[s])
	line(m,"No","- %d",g_SNum[s])
	arpvgui_menu_display(id,m,"arpstall.sure","Destroy it?","MenuPick")
}

public MenuPick(id,menu,item)
{
	new access,info[32],text[4],callback
	if(item != MENU_EXIT)
		menu_item_getinfo(menu,item,access,info,charsmax(info),text,charsmax(text),callback)
	menu_destroy(menu)
	if(item == MENU_EXIT || !on() || !is_user_alive(id) || !ARP_PlayerReady(id))
		return PLUGIN_HANDLED

	new act[2],a[12],b[12],c[12]
	parse(info,act,charsmax(act),a,charsmax(a),b,charsmax(b),c,charsmax(c))
	new s = by_num(str_to_num(a)),x = str_to_num(b),y = str_to_num(c)
	if(s < 0 || !near(id,s))
		return PLUGIN_HANDLED

	switch(act[0])
	{
		case 'B': if(x >= 0 && x < CELLS && g_CItem[s][x] && g_CNum[s][x] > 0) menu_qty(id,s,x)
		case 'Q': if(x >= 0 && x < CELLS) buy(id,s,x,y)
		case 'P': menu_cells(id,s,'S')
		case 'S': if(x >= 0 && x < CELLS) seize(id,s,x)
		case 'A':
		{
			if(!ARP_AdminAccess(id))
				return PLUGIN_HANDLED
			if(x == 3)
				menu_sure(id,s)
			else
				pick_up(id,s,x == 1 ? owner_here(g_SOwner[s]) : id,true)
		}
		case 'D': if(ARP_AdminAccess(id)) destroy(id,s)
		case 'O':
		{
			if(!owns(id,s))
				return PLUGIN_HANDLED
			switch(x)
			{
				case 1: menu_put(id,s)
				case 2: menu_cells(id,s,'T')
				case 3: menu_cells(id,s,'R')
				case 4: type(id,s,0,TYPE_NAME,"arp_stall_name","Type your stall's name: up to 32 letters.")
				case 5: turn(id,s)
				case 6: pick_up(id,s,id,false)
			}
		}
		case 'I':
		{
			// as if he dragged it in: ARP_BoxAsk decides
			if(owns(id,s) && g_SBox[s] && ARP_ValidItemId(x) && ARP_BoxPut(id,g_SBox[s],x,ARP_GetUserItemNum(id,x)) > 0)
				menu_put(id,s)
		}
		case 'T':
		{
			if(owns(id,s) && g_SBox[s] && x >= 0 && x < CELLS && g_CItem[s][x] && ARP_BoxTake(id,g_SBox[s],x,g_CNum[s][x]) > 0)
				menu_cells(id,s,'T')
		}
		case 'R':
		{
			if(owns(id,s) && x >= 0 && x < CELLS && g_CItem[s][x])
				type(id,s,x,TYPE_PRICE,"arp_stall_price","Type the price of one %s, in credits (0: not for sale).",g_CName[s][x])
		}
	}

	return PLUGIN_HANDLED
}

type(id,s,cell,what,const cmd[],const fmt[],any:...)
{
	new text[128]
	vformat(text,charsmax(text),fmt,7)
	g_Typing[id] = what
	g_TypeS[id] = g_SNum[s]
	g_TypeCell[id] = cell
	ARP_ClientPrint(id,"%s",text)
	client_cmd(id,"messagemode %s",cmd)
}

public CmdTyped(id)
{
	new what = g_Typing[id],s = by_num(g_TypeS[id]),c = g_TypeCell[id],text[64],cmd[24]
	g_Typing[id] = TYPE_NONE
	read_argv(0,cmd,charsmax(cmd))
	new bool:price_typed = equal(cmd,"arp_stall_price") != 0
	if(!what || s < 0 || !on() || !owns(id,s) || !near(id,s) || (what == TYPE_PRICE) != price_typed)
		return PLUGIN_HANDLED
	if(g_Ask[id])
	{
		ARP_ClientPrint(id,"One moment: the last change to your stall is still being written.")
		return PLUGIN_HANDLED
	}
	read_args(text,charsmax(text))
	remove_quotes(text)
	trim(text)

	if(what == TYPE_PRICE)
	{
		new price = str_to_num(text)
		if(!is_str_num(text) || price < 0 || price > PRICE_MAX || !g_CItem[s][c] || g_CNum[s][c] < 1)
		{
			ARP_ClientPrint(id,"A price is a whole number from 0 to %d.",PRICE_MAX)
			return PLUGIN_HANDLED
		}
		if(g_Books == BOOKS_CENTRAL)
		{
			if(!op(id,ASK_PRICE,s,c,0,0,"^"act^":^"price^",^"stall^":%d,^"cell^":%d,^"price^":%d,^"amount^":0",g_SNum[s],c,price))
				ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
			else
				g_CPrice[s][c] = price
		}
		else
		{
			g_CPrice[s][c] = price
			row_cell(s,c)
		}
		if(price)
			ARP_ClientPrint(id,"%s: $%d each.",g_CName[s][c],price)
		else
			ARP_ClientPrint(id,"%s is not for sale now.",g_CName[s][c])
		menu_cells(id,s,'R')
		return PLUGIN_HANDLED
	}

	// a name: printable, no quotes or backslashes, 32 at most
	new title[33],n
	for(new i;text[i] && n < 32;i++)
		if(text[i] >= ' ' && text[i] <= '~' && text[i] != '"' && text[i] != '\')
			title[n++] = text[i]
	title[n] = 0
	trim(title)
	if(strlen(title) < 2)
	{
		ARP_ClientPrint(id,"That is too short for a name.")
		return PLUGIN_HANDLED
	}
	if(g_Books == BOOKS_CENTRAL && !op(id,ASK_NAME,s,0,0,0,"^"act^":^"name^",^"stall^":%d,^"title^":^"%s^",^"amount^":0",g_SNum[s],title))
	{
		ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
		return PLUGIN_HANDLED
	}
	retitle(s,title)
	if(g_Books != BOOKS_CENTRAL)
		row_title(s)
	ARP_ClientPrint(id,"Your stall is called ^"%s^" now.",title)

	return PLUGIN_HANDLED
}

// its name, and its container's, which is made again with it
retitle(s,const title[])
{
	if(equal(title,g_STitle[s]))
		return
	copy(g_STitle[s],charsmax(g_STitle[]),title)
	box_free(s)
	box_make(s)
}

// ---------------------------------------------------------------------------------------------------------------------- buying, seizing, packing up

// what is his money, wallet first and then bank; false when it is not enough
bool:pay(id,amount)
{
	new wallet = ARP_GetUserWallet(id),bank = ARP_GetUserBank(id)
	if(amount < 0 || wallet + max(bank,0) < amount)
		return false
	new w = min(wallet,amount)
	ARP_SetUserWallet(id,wallet - w)
	if(amount > w)
		ARP_SetUserBank(id,bank - (amount - w))

	return true
}

buy(id,s,c,n)
{
	new item = g_CItem[s][c],price = g_CPrice[s][c]
	if(owns(id,s))
	{
		ARP_ClientPrint(id,"That is your own stall.")
		return
	}
	if(!item || n < 1 || n > g_CNum[s][c] || price < 1 || price > SUM_MAX / n)
	{
		ARP_ClientPrint(id,"That is not for sale any more.")
		return
	}
	if(g_Ask[id])
	{
		ARP_ClientPrint(id,"One moment: what you did before is still being written.")
		return
	}
	if(ARP_InvRoom(id,item,n) < n)
	{
		ARP_ClientPrint(id,"You have no room for that.")
		return
	}

	new amount = price * n,pct = stall_tax(g_STown[s]),tax = amount / 100 * pct + amount % 100 * pct / 100,due = amount - tax
	new had = ARP_GetUserItemNum(id,item),wallet = ARP_GetUserWallet(id),bank = ARP_GetUserBank(id),owner = owner_here(g_SOwner[s])
	if(!pay(id,amount))
	{
		ARP_ClientPrint(id,"That costs $%d: you do not have so much.",amount)
		return
	}
	ARP_SetUserItemNum(id,item,had + n)

	if(g_Books == BOOKS_CENTRAL)
	{
		if(!op(id,ASK_BUY,s,c,item,n,"^"act^":^"buy^",^"stall^":%d,^"cell^":%d,^"item^":^"%s^",^"num^":%d,^"price^":%d,^"amount^":%d,^"tax^":%d%s",
			g_SNum[s],c,g_CName[s][c],n,price,amount,tax,owner ? ",^"here^":true" : ""))
		{
			ARP_SetUserItemNum(id,item,had)
			ARP_SetUserWallet(id,wallet)
			ARP_SetUserBank(id,bank)
			ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
			return
		}
		g_AskDue[id] = due
		g_AskTax[id] = tax
		copy(g_AskTown[id],charsmax(g_AskTown[]),g_STown[s])
		copy(g_AskOwner[id],charsmax(g_AskOwner[]),owner ? g_SOwner[s] : "")
		cell_set(s,c,item,g_CName[s][c],g_CNum[s][c] - n,price)
		box_fill(s)
		return
	}

	cell_set(s,c,item,g_CName[s][c],g_CNum[s][c] - n,price)
	box_fill(s)
	ARP_SaveUser(id)
	row_cell(s,c)
	sold(id,s,item,n,amount,tax,due,g_STown[s],g_SOwner[s],owner)
}

// a sale is done: the tax to the town, the rest to the owner (in the game, or his bank in the books), and who is told
sold(id,s,item,n,amount,tax,due,const town[],const key[],owner)
{
	new name[33],buyer[33],taxed
	ARP_GetItemName(item,name,charsmax(name))
	get_user_name(id,buyer,charsmax(buyer))
	if(tax > 0 && runs("ARP_PropertyTax.amxx") && callfunc_begin("H9Tax_Credit","ARP_PropertyTax.amxx") == 1)
	{
		callfunc_push_str(town)
		callfunc_push_int(tax)
		taxed = callfunc_end()
	}

	if(owner && is_user_connected(owner))
	{
		new bank = ARP_GetUserBank(owner)
		ARP_SetUserBank(owner,bank > SUM_MAX - due ? SUM_MAX : bank + due)
		ARP_ClientPrint(owner,"Your stall sold %d %s to %s: $%d is in your bank%s.",n,name,buyer,due,tax ? " (after the sales tax)" : "")
	}
	else if(g_Books == BOOKS_LOCAL && due > 0)
	{
		new users[64],quoted[80],query[256]
		ARP_GetTable(USERS,users,charsmax(users))
		SQL_QuoteString(Empty_Handle,quoted,charsmax(quoted),key)
		formatex(query,charsmax(query),"UPDATE %s SET bankmoney=bankmoney+%d WHERE authid='%s'",users,due,quoted)
		ARP_CleverQuery(ARP_SqlHandle(),"RowDone",query)
	}
	ARP_ClientPrint(id,"You bought %d %s for $%d%s.",n,name,amount,tax ? ", sales tax included" : "")
	ARP_Log("Stalls on %s: ^"%s^" bought %d %s for $%d at stall %d of %s (tax $%d%s)",g_Map,buyer,n,name,amount,s >= 0 ? g_SNum[s] : 0,key,tax,taxed ? " to the treasury" : ", which left the game")
}

contraband(item)
{
	if(item < 1 || callfunc_begin("H9Law_Contraband","ARP_H9Wanted.amxx") != 1)
		return 0
	callfunc_push_int(item)
	callfunc_push_int(0)

	return callfunc_end()
}

seize(id,s,c)
{
	new item = g_CItem[s][c],n = g_CNum[s][c],name[33],cop[33]
	if(!h9_is_law(id) || !runs("ARP_H9Wanted.amxx") || !item || n < 1 || !contraband(item))
		return
	if(g_Ask[id])
	{
		ARP_ClientPrint(id,"One moment: what you did before is still being written.")
		return
	}
	copy(name,charsmax(name),g_CName[s][c])
	if(g_Books == BOOKS_CENTRAL && !op(id,ASK_SEIZE,s,c,item,n,"^"act^":^"seize^",^"stall^":%d,^"cell^":%d,^"item^":^"%s^",^"num^":%d,^"amount^":0",g_SNum[s],c,name,n))
	{
		ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
		return
	}
	cell_set(s,c,0,"",0,0)
	box_fill(s)
	if(g_Books != BOOKS_CENTRAL)
		row_cell(s,c)

	get_user_name(id,cop,charsmax(cop))
	ARP_ClientPrint(id,"You seized %d %s from the stall. It is gone.",n,name)
	new owner = owner_here(g_SOwner[s])
	if(owner)
		ARP_ClientPrint(owner,"The police seized %d %s from your stall: contraband.",n,name)
	ARP_Log("Stalls on %s: ^"%s^" seized %d %s (contraband) from stall %d of %s",g_Map,cop,n,name,g_SNum[s],g_SOwner[s])
	menu_cells(id,s,'S')
}

// it goes, and the stall and all that is in it go into the items of to: its owner packs it up, or an admin picks it up for its owner or himself
pick_up(id,s,to,bool:admin)
{
	if(!to || !is_user_connected(to) || !ARP_PlayerReady(to))
	{
		ARP_ClientPrint(id,"Its owner is not here.")
		return
	}
	if(g_Ask[to])
	{
		ARP_ClientPrint(id,"One moment: what was done before is still being written.")
		return
	}
	for(new c;c < CELLS;c++)
		if(g_CNum[s][c] > 0 && !g_CItem[s][c])
		{
			ARP_ClientPrint(id,"There is %s in it, which this map does not have: it can only be packed up on another map.",g_CName[s][c])
			return
		}

	// room for it all, the stall too
	new need[CELLS + 1],needN[CELLS + 1],kinds
	need[kinds] = g_Item
	needN[kinds++] = 1
	for(new c;c < CELLS;c++)
		if(g_CNum[s][c] > 0)
		{
			new k
			while(k < kinds && need[k] != g_CItem[s][c])
				k++
			if(k == kinds)
			{
				need[k] = g_CItem[s][c]
				needN[k] = 0
				kinds++
			}
			needN[k] += g_CNum[s][c]
		}
	for(new k;k < kinds;k++)
		if(ARP_InvRoom(to,need[k],needN[k]) < needN[k])
		{
			ARP_ClientPrint(id,to == id ? "You have no room for all that is in it." : "Its owner has no room for all that is in it.")
			return
		}

	g_Gives[to] = kinds
	for(new k;k < kinds;k++)
	{
		g_Give[to][k] = need[k]
		g_GiveN[to][k] = needN[k]
		ARP_SetUserItemNum(to,need[k],ARP_GetUserItemNum(to,need[k]) + needN[k])
	}

	new num = g_SNum[s]
	if(g_Books == BOOKS_CENTRAL)
	{
		if(!op(to,ASK_TAKE,s,0,0,0,"^"act^":^"take^",^"stall^":%d%s,^"amount^":0",num,admin ? ",^"admin^":true" : ""))
		{
			give_back(to)
			ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
		}
		return
	}

	ARP_SaveUser(to)
	row_del(num)
	stall_off(s)
	g_Gives[to] = 0
	packed(id,to,admin,num)
}

packed(id,to,bool:admin,num)
{
	new who[33]
	get_user_name(id,who,charsmax(who))
	if(!admin)
		ARP_ClientPrint(to,"You packed your stall up. It and all that was in it are in your inventory.")
	else
	{
		ARP_ClientPrint(id,"You picked the stall up.")
		if(to != id && is_user_connected(to))
			ARP_ClientPrint(to,"An admin picked your stall up. It and all that was in it are in your inventory.")
	}
	ARP_Log("Stalls on %s: ^"%s^" %s stall %d",g_Map,who,admin ? "picked up" : "packed up",num)
}

// what a pick-up gave him goes again
give_back(id)
{
	for(new k;k < g_Gives[id];k++)
		ARP_SetUserItemNum(id,g_Give[id][k],max(ARP_GetUserItemNum(id,g_Give[id][k]) - g_GiveN[id][k],0))
	g_Gives[id] = 0
}

destroy(id,s)
{
	new num = g_SNum[s],owner = owner_here(g_SOwner[s]),who[33] = "console"
	if(g_Books == BOOKS_CENTRAL)
	{
		g_Asker = id
		new sent
		if(central_begin("H9Central_StallSet"))
		{
			callfunc_push_int(num)
			sent = callfunc_end()
		}
		if(sent != 1)
		{
			if(id)
				ARP_ClientPrint(id,"HAVOC 9's server cannot be asked now.")
			else
				server_print("[ARP] HAVOC 9's server cannot be asked now.")
			return
		}
	}
	else
		row_del(num)
	stall_off(s)
	if(id)
	{
		get_user_name(id,who,charsmax(who))
		ARP_ClientPrint(id,"The stall is destroyed, with all that was in it.")
	}
	if(owner)
		ARP_ClientPrint(owner,"An admin destroyed your stall.")
	ARP_Log("Stalls on %s: ^"%s^" destroyed stall %d",g_Map,who,num)
}

turn(id,s)
{
	new yaw = turn_to(id,s)
	if(yaw < 0)
	{
		ARP_ClientPrint(id,"There is no room to turn it here.")
		return
	}
	// turning is not kept by the central books, which keep where it stands: it is turned here until the map changes
	g_SYaw[s] = yaw
	ent_stand(s)
	if(g_Books == BOOKS_LOCAL)
		row_turn(s)
	menu_owner(id,s)
}

// the next quarter to which it can be turned where it stands; -1 when there is no room for any
turn_to(id,s)
{
	new Float:eye[3],Float:ofs[3],Float:at[3],to = -1,ent = g_SEnt[s]
	pev(id,pev_origin,eye)
	pev(id,pev_view_ofs,ofs)
	for(new i;i < 3;i++)
		eye[i] += ofs[i]
	if(ent && pev_valid(ent))
		set_pev(ent,pev_solid,SOLID_NOT)
	for(new i = 1;i < 4 && to < 0;i++)
	{
		at = g_SAt[s]
		at[2] += 37.0
		if(fits(id,at,eye,(g_SYaw[s] + i * 90) % 360) && !walls_off(at,(g_SYaw[s] + i * 90) % 360))
			to = (g_SYaw[s] + i * 90) % 360
	}
	ent_stand(s)

	return to
}

// ---------------------------------------------------------------------------------------------------------------------- setting one down

// the place before him where a stall fits: on the ground, in his sight, with nothing in it
bool:spot(id,Float:out[3],&yaw)
{
	new Float:from[3],Float:ang[3],Float:eye[3]
	pev(id,pev_origin,from)
	pev(id,pev_v_angle,ang)
	pev(id,pev_view_ofs,eye)
	for(new i;i < 3;i++)
		eye[i] += from[i]
	// its front looks at him
	yaw = turned(ang[1] + 180.0)

	for(new Float:dist = 56.0;dist <= 96.0;dist += 10.0)
	{
		out[0] = from[0] + floatcos(ang[1],degrees) * dist
		out[1] = from[1] + floatsin(ang[1],degrees) * dist
		out[2] = from[2]
		if(fits(id,out,eye,yaw))
			return true
	}

	return false
}

// three standing players beside each other have room there, on one floor (as a crafting bench, ARP_H9Craft)
bool:fits(skip,Float:at[3],const Float:eye[3],yaw)
{
	new tr = create_tr2(),bool:ok = true,Float:p[3],Float:down[3],Float:end[3],Float:part,Float:low = 99999.0,Float:high = -99999.0
	for(new i = -1;i <= 1 && ok;i++)
	{
		p[0] = at[0] + (yaw % 180 ? 14.0 * i : 0.0)
		p[1] = at[1] + (yaw % 180 ? 0.0 : 14.0 * i)
		p[2] = at[2]
		engfunc(EngFunc_TraceHull,p,p,DONT_IGNORE_MONSTERS,HULL_HUMAN,skip,tr)
		ok = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
		if(!ok)
			break
		engfunc(EngFunc_TraceLine,eye,p,IGNORE_MONSTERS,skip,tr)
		get_tr2(tr,TR_flFraction,part)
		ok = part >= 1.0
		if(!ok)
			break
		down[0] = p[0]
		down[1] = p[1]
		down[2] = p[2] - 80.0
		engfunc(EngFunc_TraceLine,p,down,IGNORE_MONSTERS,skip,tr)
		get_tr2(tr,TR_flFraction,part)
		get_tr2(tr,TR_vecEndPos,end)
		ok = part < 1.0
		low = floatmin(low,end[2])
		high = floatmax(high,end[2])
	}
	free_tr2(tr)
	if(!ok || high - low > 6.0 || engfunc(EngFunc_PointContents,at) != CONTENTS_EMPTY)
		return false

	at[2] = high

	return true
}

// whether a stall there would shut a passage (as a crafting bench, ARP_H9Craft). at: the middle of its underside
bool:walls_off(const Float:at[3],yaw)
{
	new bool:open[3][3],tr = create_tr2(),Float:p[3]
	for(new i;i < 3;i++)
		for(new k;k < 3;k++)
		{
			if(i == 1 && k == 1)
				continue
			new Float:along = 48.0 * (i - 1),Float:off = 33.0 * (k - 1)
			p[0] = at[0] + (yaw % 180 ? along : off)
			p[1] = at[1] + (yaw % 180 ? off : along)
			p[2] = at[2] + 38.0
			engfunc(EngFunc_TraceHull,p,p,IGNORE_MONSTERS,HULL_HUMAN,0,tr)
			open[i][k] = !get_tr2(tr,TR_StartSolid) && !get_tr2(tr,TR_AllSolid)
		}
	free_tr2(tr)

	new bool:left = open[0][0] && open[0][1] && open[0][2],bool:right = open[2][0] && open[2][1] && open[2][2]
	new bool:front = open[0][0] && open[1][0] && open[2][0],bool:back = open[0][2] && open[1][2] && open[2][2]

	return (open[1][0] && open[1][2] && !left && !right) || (open[0][1] && open[2][1] && !front && !back)
}

// what a stall may not stand next to; "" when nothing is there
near_what(const Float:at[3],out[],len)
{
	new const what[][] = {"func_door","func_door_rotating","info_player_start","info_player_deathmatch","info_player_coop","func_button","trigger_teleport","func_ladder","arp_npc"}
	new const word[][] = {"a door","a door","a spawn point","a spawn point","a spawn point","a button","a teleporter","a ladder","somebody who works here"}
	new class[32],Float:from[3],ent = -1
	out[0] = 0
	from[0] = at[0]
	from[1] = at[1]
	from[2] = at[2] + 30.0
	while((ent = h9_sphere_next(ent,from,64.0)) > 0)
	{
		if(!pev_valid(ent))
			continue
		pev(ent,pev_classname,class,charsmax(class))
		for(new i;i < sizeof what;i++)
			if(equali(class,what[i]))
				copy(out,len,word[i])
	}
	for(new s;s < STALLS;s++)
		if(g_SOn[s] && get_distance_f(g_SAt[s],at) < get_pcvar_float(p_Apart))
			copy(out,len,"another stall")
}

// how many stalls his character has on every map of this server's books
mine_local(const key[])
{
	new err[128],code,Handle:conn,Handle:q,quoted[80],n,Handle:sql = ARP_SqlHandle()
	if(sql == Empty_Handle || (conn = SQL_Connect(sql,code,err,charsmax(err))) == Empty_Handle)
		return 0
	SQL_QuoteString(Empty_Handle,quoted,charsmax(quoted),key)
	q = SQL_PrepareQuery(conn,"SELECT COUNT(*) FROM arp_h9_stalls WHERE owner='%s'",quoted)
	if(SQL_Execute(q) && SQL_NumResults(q))
		n = SQL_ReadResult(q,0)
	SQL_FreeHandle(q)
	SQL_FreeHandle(conn)

	return n
}

// the item: he sets his stall down
public _Stall(id,item)
{
	if(!on() || !is_user_alive(id) || g_Books == BOOKS_WAIT || !g_HasModel)
	{
		ARP_ClientPrint(id,"You cannot set it down now.")
		return
	}
	if(get_cvar_num("arp_h9_adventure_on") > 0)
	{
		ARP_ClientPrint(id,"A stall stands in a town's market, not out here.")
		return
	}
	if(g_Ask[id])
	{
		ARP_ClientPrint(id,"One moment: what you did before is still being written.")
		return
	}

	new Float:at[3],yaw,what[32],key[36],name[33],title[33],mine,Float:from[3]
	pev(id,pev_origin,from)
	new a = area_at(from)
	if(a < 0)
	{
		ARP_ClientPrint(id,g_Areas ? "A stall can only be set down in a market. Go to one first." : "This map has no market where a stall can stand.")
		return
	}
	ARP_GetUserKey(id,key,charsmax(key))
	for(new s;s < STALLS;s++)
		if(g_SOn[s] && equal(g_SOwner[s],key))
			mine++
	if(g_Books == BOOKS_LOCAL)
		mine = max(mine,mine_local(key))
	if(mine >= get_pcvar_num(p_Own))
	{
		ARP_ClientPrint(id,"You have a stall already. Pack it up first: CTRL+E on it.")
		return
	}
	if(stalls() >= min(get_pcvar_num(p_Most),STALLS))
	{
		ARP_ClientPrint(id,"There are enough stalls on this map.")
		return
	}
	if(!(pev(id,pev_flags) & FL_ONGROUND) || !spot(id,at,yaw))
	{
		ARP_ClientPrint(id,"There is no room for a stall before you.")
		return
	}
	near_what(at,what,charsmax(what))
	if(what[0])
	{
		ARP_ClientPrint(id,"That is too near to %s.",what)
		return
	}
	if(walls_off(at,yaw))
	{
		ARP_ClientPrint(id,"It would block the way here. Set it against a wall, or in the open.")
		return
	}

	// the item goes first: a crash in between may lose a stall but never double one
	new had = ARP_GetUserItemNum(id,item)
	if(had < 1)
		return
	ARP_SetUserItemNum(id,item,had - 1)
	get_user_name(id,name,charsmax(name))
	for(new i,n;name[i] && n < 24;i++)
		if(name[i] >= ' ' && name[i] <= '~' && name[i] != '"' && name[i] != '\')
		{
			title[n++] = name[i]
			title[n] = 0
		}
	add(title,charsmax(title),"'s Stall")

	if(g_Books == BOOKS_CENTRAL)
	{
		if(!op(id,ASK_PUT,-1,0,item,1,"^"act^":^"put^",^"map^":^"%s^",^"at^":[%d,%d,%d,%d],^"title^":^"%s^",^"town^":^"%s^",^"amount^":0",
			g_Map,floatround(at[0]),floatround(at[1]),floatround(at[2]),yaw,title,g_ATown[a]))
		{
			ARP_SetUserItemNum(id,item,had)
			ARP_ClientPrint(id,"That cannot be done now. Try again in a moment.")
		}
		return
	}

	ARP_SaveUser(id)
	new s = stall_new(g_NextNum++,at,yaw,key,name,title,g_ATown[a])
	if(s >= 0)
	{
		ents_make(s)
		row_add(s)
	}
	stands(id)
}

stands(id)
{
	ARP_ClientPrint(id,"Your stall stands. E on it opens it to fill it, CTRL+E for prices, its name, and to pack it up.")
	h9vgui_notice(id,"arpstall.note",H9V_NOTICE_BANNER,"Your stall stands^nE: fill it   CTRL+E: prices, name",4.0,0.5,150,220,150,-1.0,0.45)
}

// ---------------------------------------------------------------------------------------------------------------------- admins

public CmdList(id,level,cid)
{
	if(!ARP_CmdAccess(id,cid,1))
		return PLUGIN_HANDLED
	for(new s;s < STALLS;s++)
		if(g_SOn[s])
		{
			new things
			for(new c;c < CELLS;c++)
				things += g_CNum[s][c]
			console_print(id,"%d  ^"%s^" of %s (%s), at %.0f %.0f %.0f, town %s, %d things%s",g_SNum[s],g_STitle[s],g_SOName[s],g_SOwner[s],g_SAt[s][0],g_SAt[s][1],g_SAt[s][2],g_STown[s],things,g_SEnt[s] ? "" : ", NOT STANDING")
			for(new c;c < CELLS;c++)
				if(g_CNum[s][c] > 0)
					console_print(id,"      cell %d: %d %s at $%d%s",c,g_CNum[s][c],g_CName[s][c],g_CPrice[s][c],g_CItem[s][c] ? "" : " (no such item on this map)")
		}
	console_print(id,"[ARP] %d stalls, %d markets on this map, kept %s",stalls(),g_Areas,g_Books == BOOKS_CENTRAL ? "by HAVOC 9's server" : g_Books == BOOKS_LOCAL ? "in this server's database" : "(not known yet)")

	return PLUGIN_HANDLED
}

public CmdRemove(id,level,cid)
{
	if(!ARP_CmdAccess(id,cid,1))
		return PLUGIN_HANDLED
	new text[12],s = -1
	read_argv(1,text,charsmax(text))
	if(text[0])
		s = by_num(str_to_num(text))
	else if(id)
	{
		new ent,body
		get_user_aiming(id,ent,body,get_pcvar_num(p_Reach))
		s = stall_of(ent)
	}
	if(s < 0)
	{
		console_print(id,"[ARP] There is no such stall. Look at one, or say its number (arp_h9_stall_list).")
		return PLUGIN_HANDLED
	}
	console_print(id,"[ARP] Stall %d of %s is destroyed, with all that was in it.",g_SNum[s],g_SOName[s])
	destroy(id,s)

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- where they are kept

public BooksTick()
{
	static since,next
	new now = get_systime(),what
	if(!on())
		return
	if(!since)
		since = now
	if(g_Books == BOOKS_WAIT)
	{
		if(central_begin("H9Central_State"))
			what = callfunc_end()
		// ARP_H9Central decides within its CONNECT_WAIT (150 s) while h9_presence is still reaching havoc9.org
		if(what == 2 && now - since < 200)
			return
		g_Books = what == 1 ? BOOKS_CENTRAL : BOOKS_LOCAL
		if(g_Books == BOOKS_LOCAL)
			rows_read()
	}

	// a minute apart: what changed on other servers
	if(g_Books == BOOKS_CENTRAL && now >= next)
	{
		next = now + 60
		if(central_begin("H9Central_Stalls"))
			callfunc_end()
	}

	// one the map took away (a reset) stands again
	for(new s;s < STALLS;s++)
		if(g_SOn[s] && (!g_SEnt[s] || !pev_valid(g_SEnt[s]) || pev(g_SEnt[s],pev_iuser2) != ST_MAGIC))
		{
			g_SEnt[s] = 0
			ents_make(s)
		}
		else if(g_SOn[s] && !g_SBox[s])
			box_make(s)
}

// ---- this server's database

rows_read()
{
	new err[160],code,Handle:conn,Handle:q,Float:at[3],owner[36],oname[33],title[33],town[12],item[33],map[80],Handle:sql = ARP_SqlHandle()
	if(sql == Empty_Handle || (conn = SQL_Connect(sql,code,err,charsmax(err))) == Empty_Handle)
	{
		log_amx("[ARP] stalls: no database, so no stall is kept: %s",err)
		return
	}

	new const make[][] =
	{
		"CREATE TABLE IF NOT EXISTS arp_h9_stalls (num INTEGER NOT NULL,map VARCHAR(64) NOT NULL,x INTEGER NOT NULL,y INTEGER NOT NULL,z INTEGER NOT NULL,yaw INTEGER NOT NULL,owner VARCHAR(36) NOT NULL,oname VARCHAR(80) NOT NULL,title VARCHAR(80) NOT NULL,town VARCHAR(12) NOT NULL,PRIMARY KEY(num))",
		"CREATE TABLE IF NOT EXISTS arp_h9_stall_items (num INTEGER NOT NULL,cell INTEGER NOT NULL,item VARCHAR(64) NOT NULL,count INTEGER NOT NULL,price INTEGER NOT NULL,PRIMARY KEY(num,cell))"
	}
	for(new i;i < sizeof make;i++)
	{
		q = SQL_PrepareQuery(conn,make[i])
		if(!SQL_Execute(q))
		{
			SQL_QueryError(q,err,charsmax(err))
			log_amx("[ARP] stalls: a table cannot be made: %s",err)
		}
		SQL_FreeHandle(q)
	}

	q = SQL_PrepareQuery(conn,"SELECT MAX(num) FROM arp_h9_stalls")
	if(SQL_Execute(q) && SQL_NumResults(q) && !SQL_IsNull(q,0))
		g_NextNum = SQL_ReadResult(q,0) + 1
	SQL_FreeHandle(q)

	SQL_QuoteString(Empty_Handle,map,charsmax(map),g_Map)
	q = SQL_PrepareQuery(conn,"SELECT num,x,y,z,yaw,owner,oname,title,town FROM arp_h9_stalls WHERE map='%s' ORDER BY num",map)
	if(SQL_Execute(q))
		while(SQL_MoreResults(q))
		{
			for(new i;i < 3;i++)
				at[i] = float(SQL_ReadResult(q,1 + i))
			SQL_ReadResult(q,5,owner,charsmax(owner))
			SQL_ReadResult(q,6,oname,charsmax(oname))
			SQL_ReadResult(q,7,title,charsmax(title))
			SQL_ReadResult(q,8,town,charsmax(town))
			stall_new(SQL_ReadResult(q,0),at,turned(float(SQL_ReadResult(q,4))),owner,oname,title,town)
			SQL_NextRow(q)
		}
	SQL_FreeHandle(q)

	q = SQL_PrepareQuery(conn,"SELECT i.num,i.cell,i.item,i.count,i.price FROM arp_h9_stall_items i JOIN arp_h9_stalls s ON s.num=i.num WHERE s.map='%s'",map)
	if(SQL_Execute(q))
		while(SQL_MoreResults(q))
		{
			new s = by_num(SQL_ReadResult(q,0)),c = SQL_ReadResult(q,1)
			SQL_ReadResult(q,2,item,charsmax(item))
			if(s >= 0 && c >= 0 && c < CELLS)
				cell_set(s,c,max(ARP_ItemByKey(item),0),item,SQL_ReadResult(q,3),SQL_ReadResult(q,4))
			SQL_NextRow(q)
		}
	else
	{
		SQL_QueryError(q,err,charsmax(err))
		log_amx("[ARP] stalls: the stalls cannot be read: %s",err)
	}
	SQL_FreeHandle(q)
	SQL_FreeHandle(conn)

	for(new s;s < STALLS;s++)
		if(g_SOn[s])
			ents_make(s)
	log_amx("[ARP] stalls: %d stalls on %s",stalls(),g_Map)
}

sql_run(const fmt[],any:...)
{
	static text[512]
	vformat(text,charsmax(text),fmt,2)
	ARP_CleverQuery(ARP_SqlHandle(),"RowDone",text)
}

row_add(s)
{
	new map[80],owner[80],oname[80],title[80],town[24]
	SQL_QuoteString(Empty_Handle,map,charsmax(map),g_Map)
	SQL_QuoteString(Empty_Handle,owner,charsmax(owner),g_SOwner[s])
	SQL_QuoteString(Empty_Handle,oname,charsmax(oname),g_SOName[s])
	SQL_QuoteString(Empty_Handle,title,charsmax(title),g_STitle[s])
	SQL_QuoteString(Empty_Handle,town,charsmax(town),g_STown[s])
	sql_run("INSERT INTO arp_h9_stalls (num,map,x,y,z,yaw,owner,oname,title,town) VALUES (%d,'%s',%d,%d,%d,%d,'%s','%s','%s','%s')",
		g_SNum[s],map,floatround(g_SAt[s][0]),floatround(g_SAt[s][1]),floatround(g_SAt[s][2]),g_SYaw[s],owner,oname,title,town)
}

row_del(num)
{
	sql_run("DELETE FROM arp_h9_stall_items WHERE num=%d",num)
	sql_run("DELETE FROM arp_h9_stalls WHERE num=%d",num)
}

row_turn(s)
	sql_run("UPDATE arp_h9_stalls SET yaw=%d WHERE num=%d",g_SYaw[s],g_SNum[s])

row_title(s)
{
	new title[80]
	SQL_QuoteString(Empty_Handle,title,charsmax(title),g_STitle[s])
	sql_run("UPDATE arp_h9_stalls SET title='%s' WHERE num=%d",title,g_SNum[s])
}

row_cell(s,c)
{
	if(g_CNum[s][c] < 1)
	{
		sql_run("DELETE FROM arp_h9_stall_items WHERE num=%d AND cell=%d",g_SNum[s],c)
		return
	}
	new item[80]
	SQL_QuoteString(Empty_Handle,item,charsmax(item),g_CName[s][c])
	sql_run("REPLACE INTO arp_h9_stall_items (num,cell,item,count,price) VALUES (%d,%d,'%s',%d,%d)",g_SNum[s],c,item,g_CNum[s][c],g_CPrice[s][c])
}

public RowDone(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
	if(failstate != TQUERY_SUCCESS)
		log_amx("[ARP] stalls: a stall was not written: %s",error)

// ---- HAVOC 9's (ARP_H9Central)

// What a player does, with his save (H9Central_Op; h9web arpstalls.js). The answer comes to H9Stall_Answer
op(id,what,s,cell,item,num,const fmt[],any:...)
{
	static json[200]
	new len = formatex(json,charsmax(json),"^"do^":^"stall^",")
	vformat(json[len],charsmax(json) - len,fmt,8)
	if(!central_begin("H9Central_Op"))
		return 0
	callfunc_push_int(id)
	callfunc_push_str(json,false)
	if(callfunc_end() != 1)
		return 0
	g_Ask[id] = what
	g_AskS[id] = s >= 0 ? g_SNum[s] : 0
	g_AskCell[id] = cell
	g_AskItem[id] = item
	g_AskNum[id] = num

	return 1
}

// The list of this map comes in: H9Stall_Begin, each stall (H9Stall_Add) with what is in it (H9Stall_Item), H9Stall_End
public H9Stall_Begin()
	for(new s;s < STALLS;s++)
		g_SSeen[s] = false

public H9Stall_Add(num,x,y,z,yaw,const owner[],const oname[],const title[],const town[],rev)
{
	if(g_Books != BOOKS_CENTRAL)
		return
	new s = by_num(num),Float:at[3]
	if(s < 0)
	{
		at[0] = float(x)
		at[1] = float(y)
		at[2] = float(z)
		s = stall_new(num,at,turned(float(yaw)),owner,oname,title,town)
		if(s < 0)
			return
	}
	g_SSeen[s] = true
	g_SKeep[s] = g_SRev[s] == rev
	if(g_SKeep[s])
		return
	g_SRev[s] = rev
	copy(g_SOName[s],charsmax(g_SOName[]),oname)
	retitle(s,title)
	for(new c;c < CELLS;c++)
		cell_set(s,c,0,"",0,0)
}

public H9Stall_Item(num,cell,const item[],count,price)
{
	new s = by_num(num)
	if(g_Books != BOOKS_CENTRAL || s < 0 || g_SKeep[s] || cell < 0 || cell >= CELLS)
		return
	cell_set(s,cell,max(ARP_ItemByKey(item),0),item,count,price)
}

public H9Stall_End()
{
	if(g_Books != BOOKS_CENTRAL)
		return
	for(new s;s < STALLS;s++)
	{
		if(!g_SOn[s])
			continue
		if(!g_SSeen[s])
			stall_off(s)
		else if(!g_SEnt[s])
			ents_make(s)
		else if(!g_SKeep[s])
			box_fill(s)
	}
}

// His character was loaded again or let go before an answer came: what the database has is what he has
public H9Stall_Forget(id)
	if(id >= 1 && id <= MAX_PLAYERS)
	{
		g_Ask[id] = ASK_NONE
		g_Gives[id] = 0
	}

// An admin's destruction was not written
public H9Stall_SetAnswer(ok,num,const why[])
	if(!ok && g_Asker && is_user_connected(g_Asker))
		client_print(g_Asker,print_console,"[ARP] That was not done: %s",why)

// What became of what he asked for; num is the stall. A purchase that was refused has its price back in his bank already (delta)
public H9Stall_Answer(id,ok,num,delta,const message[])
{
	if(id < 1 || id > MAX_PLAYERS || !g_Ask[id])
		return
	new what = g_Ask[id],item = g_AskItem[id],n = g_AskNum[id],had = item > 0 ? ARP_GetUserItemNum(id,item) : 0
	g_Ask[id] = ASK_NONE

	if(!ok)
	{
		// refused: what he had stays his, and the stall is read again as the books have it
		new s = by_num(g_AskS[id])
		if(s >= 0)
			g_SRev[s] = -1
		switch(what)
		{
			case ASK_PUT, ASK_STOCK: ARP_SetUserItemNum(id,item,had + n)
			case ASK_UNSTOCK, ASK_BUY: ARP_SetUserItemNum(id,item,max(had - n,0))
			case ASK_TAKE: give_back(id)
		}
		if(what != ASK_NAME && what != ASK_PRICE && what != ASK_SEIZE)
			ARP_SaveUser(id)
		if(what == ASK_BUY && delta > 0)
			ARP_ClientPrint(id,"%s The $%d is back in your bank.",message,delta)
		else
			ARP_ClientPrint(id,"%s",message)
	}
	else switch(what)
	{
		case ASK_PUT: stands(id)
		case ASK_TAKE:
		{
			new s = by_num(num)
			if(s >= 0)
				stall_off(s)
			g_Gives[id] = 0
			packed(id,id,false,num)
		}
		case ASK_BUY:
		{
			// its owner plays here: he is paid now; if he left meanwhile the buyer's next op owes it to him
			new owner = g_AskOwner[id][0] ? owner_here(g_AskOwner[id]) : 0
			if(g_AskOwner[id][0] && !owner && g_AskDue[id] > 0 && callfunc_begin("H9Central_Owe","ARP_H9Central.amxx") == 1)
			{
				callfunc_push_int(id)
				callfunc_push_str(g_AskOwner[id][3],false)
				callfunc_push_int(g_AskDue[id])
				callfunc_push_int(1)
				callfunc_end()
			}
			sold(id,by_num(num),item,n,g_AskDue[id] + g_AskTax[id],g_AskTax[id],g_AskDue[id],g_AskTown[id],g_AskOwner[id],owner)
		}
	}

	// the list as it is now
	if(central_begin("H9Central_Stalls"))
		callfunc_end()
}

// ---------------------------------------------------------------------------------------------------------------------- players

public client_disconnected(id)
{
	g_ShowTo[id] = false
	g_Ask[id] = ASK_NONE
	g_Gives[id] = 0
	g_Typing[id] = TYPE_NONE
}
