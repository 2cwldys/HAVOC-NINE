#include <amxmodx>
#include <amxmisc>
#include <engine>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <tsx>
#include <tsfun>
#include <ApolloRP_Items>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Piece>
#include <h9_vgui>

// H9: ARP_H9Mining -- the crystals of the asteroid, the Mining Laser that breaks them, and Spice (arp_h9_mining 1; docs\ARP_MINING.txt is the guide).
//
// THE ITEMS: six crystals, Quartz Crystal (white) to Voidstone Crystal (violet), and Spice. Ordinary Apollo RP items: they stack (inventory.ini), lie in packs, are traded,
// stored and lost at death as anything else. The Black Markets of the roleplay maps buy them (npcs.ini buy lines, which arp_h9_market moves between 70 and 140 percent and
// lowers with every one sold). msscript gives the same items through its BELONGING scripts (msscript\scripts\items\crystal_*.script, spice.script). This plugin is the last
// in plugins.ini that registers items, so no other item's number moves.
//
// THE CRYSTALS THAT ARE MINED stand where configs\arp\maps\<map>\crystals.ini puts them (export-map\adv_space_asteroid\build.mjs writes it): a line
// "crystal <kind> <x> <y> <z> [yaw]" or "spice <x> <y> <z> [yaw]", the point of the floor it stands on. Each is an info_target with models\h9\crystal.mdl (its skin is the kind)
// or models\h9\spice.mdl, solid, that only the Mining Laser (TS weapon 45, TSW_MININGLASER) hurts: every hit of the laser adds the time since that player's last hit on it
// (at most 0.2 seconds, 0.1 for the first) to its work, and a kind's toughness (configs\arp\crystals.ini) is the seconds of steady beam it takes. Two players on one go twice
// as fast. The cracks grow in four steps (the model's bodies 0 to 3), the beam lights it in its colour, and the bar over the middle of the screen says how far it is. When the
// beam lets go the work waits arp_h9_mining_keep seconds, then goes back as fast as it was made. Broken, it is a stump (body 4) for its regrow seconds and then whole again.
// The pieces lie in one ordinary pack at its foot (ARP_DropPack, moved there; its model is itemmodels.ini's, models\h9\w_crystal.mdl with the kind's skin), which E picks up.
//
// NOISE: the laser's shots are heard by msscript's monsters as all gunfire is (msscript\src\monsters\hearing.cpp: 1024 units at the shooter, 384 where it lands). msscript
// has no command to wake monsters, so the cracks and the break are only sounds, heard as far as the kind's loud says.
//
// PAY BY WORK (ARP_H9PiecePay): each player who beamed at a crystal that breaks is paid for his own seconds of beam on it, the work "mine" of piecepay.ini. Not for Spice.
// Only where ARP_H9PiecePay runs: ARP_Core pauses it on an adventure map such as the asteroid, as no job is paid there.
//
// THE LAW: a kind with contraband 1 in crystals.ini (Pyrope and Voidstone as shipped) and Spice always are contraband (ARP_H9Wanted asks H9Mine_Contraband): police find
// and take them as any contraband, a stall's are seized, and a search fines each unit of them (H9Mine_Fine: the kind's fine, Spice's arp_h9_spice_fine) in place of the
// flat arp_h9_law_fine for each.
//
// SPICE is a drug (the item's handler _Spice). A dose lasts arp_h9_spice_time seconds: the health and its most are arp_h9_spice_health percent higher, the damage he takes
// arp_h9_spice_resist percent lower and the damage he deals to players arp_h9_spice_damage percent higher. A dose taken while one lasts starts the time again and adds
// nothing. When it ends the most is what it was and the health no more than that, never below 1. spice_on and spice_off are the start and the end, the screen's gold haze in
// them; ARP_H9SpiceUntil (include\ApolloRP_H9Mining.inc) and H9Spice_Left (callfunc) say who is on it and until when.

public plugin_natives()
{
	register_library("arp_h9mining")
	register_native("ARP_H9SpiceUntil","_SpiceUntil")
	set_native_filter("NativeFilter")
}

// without ARP_H9PiecePay nobody is paid for mining (h9_piece_work asks only when it runs)
public NativeFilter(const name[],index,trap)
	return (!trap && equal(name,"ARP_H9AddEarned")) ? PLUGIN_HANDLED : PLUGIN_CONTINUE

#define KINDS     7
#define SPICE     6                  // the kind that is Spice
#define ROCKS     192                // crystals on a map at most
#define TICK      0.2
#define ROCK_MAGIC 0x4D494E45        // pev iuser4 of a crystal
#define FIRST_HIT 0.1                // the work of a player's first hit
#define MOST_HIT  0.2                // ... and the most one hit adds
#define BEAM_GONE 0.4                // seconds without a hit after which a player no longer beams at it
#define TASK_SPICE 52300
#define TASK_PULSE 52400

new const ROCK_CLASS[] = "arp_h9_crystal"
new const MDL_CRYSTAL[] = "models/h9/crystal.mdl"
new const MDL_SPICE[] = "models/h9/spice.mdl"
new const MDL_GIBS[] = "models/glassgibs.mdl"
new const SND_SPICE[] = "player/heartbeat_noloop.wav"

// the kinds: the word of the files, the item's name and its description (these names are the msscript BELONGING scripts' too; tools\check_crafting.mjs reads them here)
new const g_KWord[KINDS][] = {"quartz","azurite","verdite","aurite","pyrope","voidstone","spice"}
new const g_KName[KINDS][] = {"Quartz Crystal","Azurite Crystal","Verdite Crystal","Aurite Crystal","Pyrope Crystal","Voidstone Crystal","Spice"}
// as shipped in crystals.ini: what it reads when the file or a line is not there
new const g_KDefPrice[KINDS] = {150,400,900,2000,4500,12000,20000}
new const Float:g_KDefTough[KINDS] = {4.0,7.0,11.0,16.0,22.0,30.0,40.0}
new const g_KDefRegrow[KINDS] = {1200,1200,1200,1200,1200,1200,2400}
new const g_KDefYield[KINDS][2] = {{2,4},{2,3},{1,3},{1,2},{1,2},{1,1},{1,3}}
new const g_KDefLoud[KINDS] = {1000,1100,1200,1300,1400,1600,1600}
new const g_KDefContra[KINDS] = {0,0,0,0,1,1,1}
new const g_KDefFine[KINDS] = {0,0,0,0,750,750,0}
new const g_KDefLight[KINDS][3] = {{220,235,255},{60,130,255},{60,255,110},{255,200,50},{255,50,40},{170,60,255},{255,140,30}}

new const g_Crack[][] = {"debris/glass1.wav","debris/glass2.wav","debris/glass3.wav","debris/glass4.wav"}
new const g_Break[][] = {"debris/bustglass1.wav","debris/bustglass2.wav","debris/bustglass3.wav"}
new bool:g_CrackOk[sizeof g_Crack]
new bool:g_BreakOk[sizeof g_Break]
new bool:g_SpiceSnd
new g_Gibs

new p_On,p_Keep,p_Light
new p_SpiceFine,p_SpiceTime,p_SpiceHealth,p_SpiceResist,p_SpiceDamage

new g_Map[64]
new bool:g_HasCrystal,bool:g_HasSpice         // the models are on the server and precached

// the kinds as crystals.ini has them
new g_KItem[KINDS]
new g_KPrice[KINDS]
new Float:g_KTough[KINDS]
new g_KRegrow[KINDS]
new g_KYield[KINDS][2]
new g_KLoud[KINDS]
new g_KContra[KINDS]
new g_KFine[KINDS]
new g_KLight[KINDS][3]

// the crystals of this map
new g_Rocks
new g_REnt[ROCKS]
new g_RKind[ROCKS]
new Float:g_RAt[ROCKS][3]
new Float:g_RYaw[ROCKS]
new Float:g_RWork[ROCKS]               // seconds of beam it has had
new Float:g_RLast[ROCKS]               // the last hit
new g_RStage[ROCKS]                    // the body: 0 to 3 cracks, 4 the stump
new Float:g_RBack[ROCKS]               // the stump grows back then; 0: it stands
new Float:g_RBy[ROCKS][MAX_PLAYERS + 1]   // each player's seconds of beam on it
new Float:g_RLit[ROCKS]                // its light was sent then
new bool:g_RAdmin[ROCKS]               // an admin put it there (arp_h9_mining_add): not in the file

// a player
new g_PRock[MAX_PLAYERS + 1]           // the crystal he beams at, plus one
new Float:g_PLast[MAX_PLAYERS + 1]     // his last hit on it
new Float:g_PBar[MAX_PLAYERS + 1]      // his bar was sent then
new Float:g_PTold[MAX_PLAYERS + 1]     // he was told that only the laser cuts crystal then

// Spice
new Float:g_SpiceUntil[MAX_PLAYERS + 1]
new Float:g_SpiceBase[MAX_PLAYERS + 1] // his most health before the dose
new g_FwdOn,g_FwdOff

public plugin_precache()
{
	get_mapname(g_Map,charsmax(g_Map))
	h9vgui_precache()

	kinds_read()
	if(!h9_cfg_num("arp_h9_mining",0))
		return

	// the models only where the map has places for them
	new bool:crystal,bool:spice
	places_scan(crystal,spice)
	if(crystal)
	{
		g_HasCrystal = bool:file_exists(MDL_CRYSTAL,true)
		if(g_HasCrystal)
			precache_model(MDL_CRYSTAL)
		else
			log_amx("[ARP] mining: %s is missing: no crystal stands on this map",MDL_CRYSTAL)
	}
	if(spice)
	{
		g_HasSpice = bool:file_exists(MDL_SPICE,true)
		if(g_HasSpice)
			precache_model(MDL_SPICE)
		else
			log_amx("[ARP] mining: %s is missing: no spice stands on this map",MDL_SPICE)
	}
	if(crystal || spice)
	{
		for(new i;i < sizeof g_Crack;i++)
			g_CrackOk[i] = mn_sound(g_Crack[i])
		for(new i;i < sizeof g_Break;i++)
			g_BreakOk[i] = mn_sound(g_Break[i])
		if(file_exists(MDL_GIBS,true))
			g_Gibs = precache_model(MDL_GIBS)
	}
	g_SpiceSnd = mn_sound(SND_SPICE)
}

bool:mn_sound(const sample[])
{
	new path[96]
	formatex(path,charsmax(path),"sound/%s",sample)
	if(!file_exists(path,true))
		return false

	precache_sound(sample)
	return true
}

public plugin_init()
{
	register_plugin("ARP - H9 Mining","1.0","HAVOC 9")
	h9vgui_init("mining")

	// 1: the crystals, Spice and the crystals that stand on a map to mine. 0: none are registered or stand (stock ARP; a change needs a map change)
	p_On = register_cvar("arp_h9_mining","0")
	// seconds the work on a crystal waits after the beam lets go, before it goes back
	p_Keep = register_cvar("arp_h9_mining_keep","15")
	// 1: a crystal under the beam lights its surroundings in its colour, and flashes when it breaks
	p_Light = register_cvar("arp_h9_mining_light","1")
	// a search's fine for each unit of Spice it finds, the whole stack counted (ARP_H9Wanted)
	p_SpiceFine = register_cvar("arp_h9_spice_fine","1000")
	// a dose of Spice: seconds it lasts, percent more health (and most health), percent less damage taken, percent more damage dealt to players
	p_SpiceTime = register_cvar("arp_h9_spice_time","120")
	p_SpiceHealth = register_cvar("arp_h9_spice_health","5")
	p_SpiceResist = register_cvar("arp_h9_spice_resist","5")
	p_SpiceDamage = register_cvar("arp_h9_spice_damage","2")

	RegisterHam(Ham_TakeDamage,"info_target","RockHurt")
	RegisterHam(Ham_TakeDamage,"player","PlayerHurt")
	RegisterHam(Ham_Killed,"player","PlayerKilled",1)

	register_concmd("arp_h9_mining_list","CmdList",ADMIN_KICK,"- the crystals of this map: kind, place, work, regrowing")
	register_concmd("arp_h9_mining_regrow","CmdRegrow",ADMIN_KICK,"- every broken crystal of this map grows back now, and all work is undone")
	register_concmd("arp_h9_mining_add","CmdAdd",ADMIN_KICK,"<kind> - puts a crystal where you look until the map changes (quartz ... voidstone, spice)")
	register_srvcmd("arp_h9_mining_reload","CmdReload",_,"- reads configs\arp\crystals.ini again (the kinds; the places need a map change)")

	g_FwdOn = CreateMultiForward("ARP_H9_SpiceOn",ET_IGNORE,FP_CELL,FP_CELL)
	g_FwdOff = CreateMultiForward("ARP_H9_SpiceOff",ET_IGNORE,FP_CELL,FP_CELL)

	set_task(TICK,"Tick",_,_,_,"b")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Mining","1.0","HAVOC 9","Crystals, the Mining Laser and Spice")

public ARP_Error(const Reason[])
	pause("d")

public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_mining",0))
		return

	// literal names: tools\check_crafting.mjs and the msscript scripts know them so
	g_KItem[0] = ARP_RegisterItem("Quartz Crystal","_Crystal","A clear white crystal from the asteroid. Black Markets buy it.",0)
	g_KItem[1] = ARP_RegisterItem("Azurite Crystal","_Crystal","A blue crystal from the asteroid. Black Markets buy it.",0)
	g_KItem[2] = ARP_RegisterItem("Verdite Crystal","_Crystal","A green crystal from the asteroid's mine. Black Markets buy it.",0)
	g_KItem[3] = ARP_RegisterItem("Aurite Crystal","_Crystal","A golden crystal from deep in the asteroid. Black Markets buy it.",0)
	g_KItem[4] = ARP_RegisterItem("Pyrope Crystal","_Crystal","A red crystal from the asteroid's heart. Black Markets buy it.",0)
	g_KItem[5] = ARP_RegisterItem("Voidstone Crystal","_Crystal","The rarest crystal, violet and cold. Black Markets buy it.",0)
	g_KItem[SPICE] = ARP_RegisterItem("Spice","_Spice","An illegal drug from the asteroid's depths. Use it to take a dose.",1)
}

public plugin_cfg()
	places_read()

public client_disconnected(id)
{
	g_PRock[id] = 0
	if(g_SpiceUntil[id] > 0.0)
		spice_end(id,true)
}

// ---------------------------------------------------------------------------------------------------------------------- crystals.ini: the kinds

kinds_read()
{
	for(new k;k < KINDS;k++)
	{
		g_KPrice[k] = g_KDefPrice[k]
		g_KTough[k] = g_KDefTough[k]
		g_KRegrow[k] = g_KDefRegrow[k]
		g_KYield[k] = g_KDefYield[k]
		g_KLoud[k] = g_KDefLoud[k]
		g_KContra[k] = g_KDefContra[k]
		g_KFine[k] = g_KDefFine[k]
		g_KLight[k] = g_KDefLight[k]
	}

	new path[128]
	get_configsdir(path,charsmax(path))
	add(path,charsmax(path),"/arp/crystals.ini")
	new fp = fopen(path,"rt")
	if(!fp)
	{
		log_amx("[ARP] mining: %s is not there: the kinds are as shipped",path)
		return
	}

	new line[160],key[24],value[96],k = -1,a[12],b[12],c[12]
	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		if(!line[0] || line[0] == ';' || line[0] == '/')
			continue

		if(line[0] == '[')
		{
			replace(line,charsmax(line),"[","")
			replace(line,charsmax(line),"]","")
			trim(line)
			k = kind_word(line)
			if(k < 0)
				log_amx("[ARP] mining: crystals.ini has a kind [%s] that there is not",line)
			continue
		}
		if(k < 0)
			continue

		strtok(line,key,charsmax(key),value,charsmax(value),'=')
		trim(key)
		trim(value)
		if(equali(key,"price"))
			g_KPrice[k] = max(str_to_num(value),0)
		else if(equali(key,"toughness"))
			g_KTough[k] = floatclamp(str_to_float(value),0.5,600.0)
		else if(equali(key,"regrow"))
			g_KRegrow[k] = clamp(str_to_num(value),10,86400)
		else if(equali(key,"yield"))
		{
			a[0] = 0
			b[0] = 0
			parse(value,a,charsmax(a),b,charsmax(b))
			g_KYield[k][0] = clamp(str_to_num(a),1,50)
			g_KYield[k][1] = clamp(b[0] ? str_to_num(b) : g_KYield[k][0],g_KYield[k][0],50)
		}
		else if(equali(key,"loud"))
			g_KLoud[k] = clamp(str_to_num(value),100,6000)
		else if(equali(key,"contraband"))
			g_KContra[k] = str_to_num(value) ? 1 : 0
		else if(equali(key,"fine"))
			g_KFine[k] = max(str_to_num(value),0)
		else if(equali(key,"light"))
		{
			a[0] = 0
			b[0] = 0
			c[0] = 0
			parse(value,a,charsmax(a),b,charsmax(b),c,charsmax(c))
			g_KLight[k][0] = clamp(str_to_num(a),0,255)
			g_KLight[k][1] = clamp(str_to_num(b),0,255)
			g_KLight[k][2] = clamp(str_to_num(c),0,255)
		}
		else
			log_amx("[ARP] mining: crystals.ini [%s] has a line it does not know: %s",g_KWord[k],line)
	}
	fclose(fp)

	// Spice is always contraband, and its fine is arp_h9_spice_fine's
	g_KContra[SPICE] = 1
}

kind_word(const word[])
{
	for(new k;k < KINDS;k++)
		if(equali(word,g_KWord[k]))
			return k

	return -1
}

kind_of_item(item)
{
	if(item < 1)
		return -1
	for(new k;k < KINDS;k++)
		if(g_KItem[k] == item)
			return k

	return -1
}

// ---------------------------------------------------------------------------------------------------------------------- the map's places

places_path(path[],len)
{
	get_configsdir(path,len)
	format(path,len,"%s/arp/maps/%s/crystals.ini",path,g_Map)
}

// whether the map's file has crystals and spice, for the precache
places_scan(&bool:crystal,&bool:spice)
{
	new path[160],line[160],word[16]
	places_path(path,charsmax(path))
	new fp = fopen(path,"rt")
	if(!fp)
		return

	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		word[0] = 0
		parse(line,word,charsmax(word))
		if(equali(word,"crystal"))
			crystal = true
		else if(equali(word,"spice"))
			spice = true
	}
	fclose(fp)
}

places_read()
{
	if(!h9_cfg_num("arp_h9_mining",0) || (!g_HasCrystal && !g_HasSpice))
		return

	new path[160],line[192],word[16],kind[16],xs[16],ys[16],zs[16],yaw[16],n
	places_path(path,charsmax(path))
	new fp = fopen(path,"rt")
	if(!fp)
		return

	while(!feof(fp))
	{
		line[0] = 0
		fgets(fp,line,charsmax(line))
		trim(line)
		n++
		if(!line[0] || line[0] == ';' || line[0] == '/')
			continue

		word[0] = 0
		kind[0] = 0
		xs[0] = 0
		ys[0] = 0
		zs[0] = 0
		yaw[0] = 0
		new k = -1
		if(equali(line,"spice",5))
		{
			parse(line,word,charsmax(word),xs,charsmax(xs),ys,charsmax(ys),zs,charsmax(zs),yaw,charsmax(yaw))
			k = SPICE
		}
		else if(equali(line,"crystal",7))
		{
			parse(line,word,charsmax(word),kind,charsmax(kind),xs,charsmax(xs),ys,charsmax(ys),zs,charsmax(zs),yaw,charsmax(yaw))
			k = kind_word(kind)
			if(k == SPICE)
				k = -1
		}
		if(k < 0 || !zs[0])
		{
			log_amx("[ARP] mining: %s, line %d: not a crystal or spice and its place: %s",path,n,line)
			continue
		}

		new Float:at[3]
		at[0] = str_to_float(xs)
		at[1] = str_to_float(ys)
		at[2] = str_to_float(zs)
		if(rock_add(k,at,yaw[0] ? str_to_float(yaw) : random_float(0.0,360.0)) == -1)
			break
	}
	fclose(fp)

	if(g_Rocks)
		log_amx("[ARP] mining: %d crystals stand on %s",g_Rocks,g_Map)
}

// one more crystal: its index, -1 when none can stand
rock_add(k,const Float:at[3],Float:yaw)
{
	if(g_Rocks >= ROCKS)
	{
		log_amx("[ARP] mining: more than %d crystals on %s: the rest are left out",ROCKS,g_Map)
		return -1
	}
	if(k == SPICE ? !g_HasSpice : !g_HasCrystal)
		return -2

	new ent = create_entity("info_target")
	if(!ent)
		return -1

	new r = g_Rocks++
	g_REnt[r] = ent
	g_RKind[r] = k
	g_RYaw[r] = yaw
	g_RAdmin[r] = false

	// the floor under the point the file gives, if it is a little off
	new Float:from[3],Float:to[3],Float:end[3]
	from = at
	to = at
	from[2] += 16.0
	to[2] -= 64.0
	engfunc(EngFunc_TraceLine,from,to,IGNORE_MONSTERS,0,0)
	new Float:frac
	get_tr2(0,TR_flFraction,frac)
	g_RAt[r] = at
	if(frac < 1.0 && !get_tr2(0,TR_StartSolid))
	{
		get_tr2(0,TR_vecEndPos,end)
		g_RAt[r][2] = end[2]
	}

	set_pev(ent,pev_classname,ROCK_CLASS)
	engfunc(EngFunc_SetModel,ent,k == SPICE ? MDL_SPICE : MDL_CRYSTAL)
	set_pev(ent,pev_skin,k == SPICE ? 0 : k)
	new Float:ang[3]
	ang[1] = yaw
	set_pev(ent,pev_angles,ang)
	set_pev(ent,pev_movetype,MOVETYPE_NONE)
	set_pev(ent,pev_solid,SOLID_BBOX)
	set_pev(ent,pev_takedamage,DAMAGE_YES)
	set_pev(ent,pev_health,1000000.0)
	set_pev(ent,pev_iuser3,r)
	set_pev(ent,pev_iuser4,ROCK_MAGIC)
	engfunc(EngFunc_SetOrigin,ent,g_RAt[r])
	rock_whole(r)

	return r
}

rock_of(ent)
{
	if(ent <= MAX_PLAYERS || !pev_valid(ent) || pev(ent,pev_iuser4) != ROCK_MAGIC)
		return -1

	new r = pev(ent,pev_iuser3)
	return r >= 0 && r < g_Rocks && g_REnt[r] == ent ? r : -1
}

// whole: its full box and no cracks
rock_whole(r)
{
	g_RWork[r] = 0.0
	g_RStage[r] = 0
	g_RBack[r] = 0.0
	for(new id;id <= MAX_PLAYERS;id++)
		g_RBy[r][id] = 0.0
	rock_size(r)
	rock_look(r)
}

rock_size(r)
{
	// crystal.mdl: about 42 across and 56 high, its stump 19; spice.mdl lower. The box is a little inside them, so nobody sticks on an edge
	new Float:high = g_RKind[r] == SPICE ? 30.0 : 50.0
	if(g_RStage[r] >= 4)
		high = g_RKind[r] == SPICE ? 10.0 : 17.0
	new Float:lo[3] = {-17.0,-17.0,0.0},Float:hi[3]
	hi[0] = 17.0
	hi[1] = 17.0
	hi[2] = high
	engfunc(EngFunc_SetSize,g_REnt[r],lo,hi)
}

// its body by the work done, and the glow of the beam
rock_look(r)
{
	new ent = g_REnt[r],k = g_RKind[r]
	set_pev(ent,pev_body,g_RStage[r])
	if(g_RStage[r] < 4 && g_RWork[r] > 0.0)
	{
		new Float:f = floatmin(g_RWork[r] / g_KTough[k],1.0),Float:c[3]
		for(new i;i < 3;i++)
			c[i] = float(g_KLight[k][i])
		set_pev(ent,pev_renderfx,kRenderFxGlowShell)
		set_pev(ent,pev_rendercolor,c)
		set_pev(ent,pev_rendermode,kRenderNormal)
		set_pev(ent,pev_renderamt,3.0 + 9.0 * f)
	}
	else
	{
		set_pev(ent,pev_renderfx,kRenderFxNone)
		set_pev(ent,pev_renderamt,255.0)
	}
}

stage_for(r)
{
	new Float:f = g_RWork[r] / g_KTough[g_RKind[r]]
	return f < 0.25 ? 0 : f < 0.5 ? 1 : f < 0.75 ? 2 : 3
}

// ---------------------------------------------------------------------------------------------------------------------- the beam

public RockHurt(ent,inflictor,attacker,Float:damage,bits)
{
	new r = rock_of(ent)
	if(r < 0)
		return HAM_IGNORED
	if(!get_pcvar_num(p_On) || g_RStage[r] >= 4 || attacker < 1 || attacker > MAX_PLAYERS || !is_user_alive(attacker))
		return HAM_SUPERCEDE

	new Float:now = get_gametime(),dummy
	if(ts_getuserwpn(attacker,dummy,dummy,dummy,dummy) != TSW_MININGLASER)
	{
		if(now >= g_PTold[attacker])
		{
			g_PTold[attacker] = now + 5.0
			ARP_ClientPrint(attacker,"Only a Mining Laser cuts %s.",g_RKind[r] == SPICE ? "the spice crust" : "crystal")
		}
		return HAM_SUPERCEDE
	}

	new Float:dt = FIRST_HIT
	if(g_PRock[attacker] == r + 1 && now - g_PLast[attacker] < BEAM_GONE)
		dt = floatmin(now - g_PLast[attacker],MOST_HIT)
	g_PRock[attacker] = r + 1
	g_PLast[attacker] = now
	if(dt <= 0.0)
		return HAM_SUPERCEDE

	new k = g_RKind[r]
	g_RWork[r] += dt
	g_RBy[r][attacker] += dt
	g_RLast[r] = now

	if(g_RWork[r] >= g_KTough[k])
	{
		rock_break(r,attacker)
		return HAM_SUPERCEDE
	}

	new stage = stage_for(r)
	if(stage != g_RStage[r])
	{
		if(stage > g_RStage[r])
			rock_sound(r,g_Crack,g_CrackOk,sizeof g_Crack,0.75)
		g_RStage[r] = stage
	}
	rock_look(r)
	rock_light(r,now,false)
	bar(attacker,r,now,false)

	return HAM_SUPERCEDE
}

// one of the sounds, as loud as the kind is
rock_sound(r,const list[][],const bool:ok[],num,Float:vol)
{
	new pick[8],n
	for(new i;i < num && n < sizeof pick;i++)
		if(ok[i])
			pick[n++] = i
	if(!n)
		return

	new Float:attn = floatclamp(1000.0 / float(g_KLoud[g_RKind[r]]),0.1,4.0)
	emit_sound(g_REnt[r],CHAN_BODY,list[pick[random(n)]],vol,attn,0,random_num(92,108))
}

// the light of the beam (arp_h9_mining_light), brighter as the work goes on; a flash when it breaks
rock_light(r,Float:now,bool:flash)
{
	if(!get_pcvar_num(p_Light) || (!flash && now - g_RLit[r] < 0.3))
		return

	g_RLit[r] = now
	new k = g_RKind[r],Float:f = floatmin(g_RWork[r] / g_KTough[k],1.0)
	new at[3]
	at[0] = floatround(g_RAt[r][0])
	at[1] = floatround(g_RAt[r][1])
	at[2] = floatround(g_RAt[r][2] + 32.0)

	message_begin(MSG_PVS,SVC_TEMPENTITY,at)
	write_byte(TE_DLIGHT)
	write_coord(at[0])
	write_coord(at[1])
	write_coord(at[2])
	write_byte(flash ? 30 : 10 + floatround(10.0 * f))
	write_byte(g_KLight[k][0])
	write_byte(g_KLight[k][1])
	write_byte(g_KLight[k][2])
	write_byte(flash ? 8 : 4)
	write_byte(flash ? 40 : 10)
	message_end()
}

// his bar: the kind and how far the work is
bar(id,r,Float:now,bool:last)
{
	if(!last && now - g_PBar[id] < 0.2)
		return

	g_PBar[id] = now
	new k = g_RKind[r],text[96],permille = floatround(1000.0 * floatmin(g_RWork[r] / g_KTough[k],1.0))
	if(last)
		formatex(text,charsmax(text),"%s^nThe cracks hold for %d seconds",g_KName[k],max(get_pcvar_num(p_Keep),0))
	else
		formatex(text,charsmax(text),"%s^n%s",g_KName[k],permille < 250 ? "Cutting" : permille < 500 ? "It cracks" : permille < 750 ? "It splits" : "Nearly through")
	h9vgui_notice_bar(id,"mining.bar",text,permille,last ? 2.5 : 0.8,g_KLight[k][0] / 2 + 100,g_KLight[k][1] / 2 + 100,g_KLight[k][2] / 2 + 100,-1.0,0.62)
}

// it breaks: the pieces in a pack at its foot, the pay, the stump
rock_break(r,by)
{
	new k = g_RKind[r],Float:now = get_gametime()
	rock_sound(r,g_Break,g_BreakOk,sizeof g_Break,1.0)
	rock_light(r,now,true)
	gibs(r)

	new n = random_num(g_KYield[k][0],g_KYield[k][1])
	new most = by,bool:pay = k != SPICE && paid()
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id) && g_RBy[r][id] > g_RBy[r][most])
			most = id
	pieces(r,most,n)

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(g_PRock[id] == r + 1)
			g_PRock[id] = 0
		if(g_RBy[r][id] <= 0.0 || !is_user_connected(id))
			continue

		if(pay)
			h9_piece_work(id,floatround(g_RBy[r][id]),"mine")
		h9vgui_notice_bar(id,"mining.bar",k == SPICE ? "Spice^nThe crust breaks open" : "The crystal breaks^nPick up the pieces (E)",1000,2.5,150,220,150,-1.0,0.62)
	}
	ARP_ClientPrint(most,"%s breaks: %d piece%s lie%s at its foot. E picks %s up.",g_KName[k],n,n == 1 ? "" : "s",n == 1 ? "s" : "",n == 1 ? "it" : "them")

	g_RWork[r] = 0.0
	g_RStage[r] = 4
	g_RBack[r] = now + float(g_KRegrow[k])
	for(new id;id <= MAX_PLAYERS;id++)
		g_RBy[r][id] = 0.0
	rock_size(r)
	rock_look(r)
}

// whether ARP_H9PiecePay runs: on an adventure map ARP_Core pauses it (nothing is paid by work there), and a native of a paused plugin is an error
bool:paid()
{
	new plugin = is_plugin_loaded("ARP_H9PiecePay.amxx",true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))
	return equal(status,"running") || equal(status,"debug")
}

// the pack of n pieces at its foot, on the side of the one who broke it
pieces(r,id,n)
{
	new k = g_RKind[r]
	if(!g_KItem[k] || !is_user_connected(id))
		return

	new pack = ARP_DropPack(id,g_KItem[k],n)
	if(pack < 1 || !pev_valid(pack))
		return

	new Float:me[3],Float:at[3],Float:d[3],Float:len
	pev(id,pev_origin,me)
	for(new i;i < 2;i++)
		d[i] = me[i] - g_RAt[r][i]
	len = floatsqroot(d[0] * d[0] + d[1] * d[1])
	if(len < 1.0)
	{
		d[0] = 1.0
		len = 1.0
	}
	at[0] = g_RAt[r][0] + d[0] / len * 30.0
	at[1] = g_RAt[r][1] + d[1] / len * 30.0
	at[2] = g_RAt[r][2] + 24.0

	new Float:was[3]
	pev(pack,pev_origin,was)
	entity_set_origin(pack,at)
	drop_to_floor(pack)
	set_pev(pack,pev_skin,k == SPICE ? 0 : k)

	// the picture over the pack goes with it (ARP_Core's iuser3)
	new icon = pev(pack,pev_iuser3),Float:now[3]
	if(icon > MAX_PLAYERS && pev_valid(icon))
	{
		new Float:ip[3]
		pev(pack,pev_origin,now)
		pev(icon,pev_origin,ip)
		for(new i;i < 3;i++)
			ip[i] += now[i] - was[i]
		entity_set_origin(icon,ip)
	}
}

gibs(r)
{
	if(!g_Gibs)
		return

	new at[3]
	at[0] = floatround(g_RAt[r][0])
	at[1] = floatround(g_RAt[r][1])
	at[2] = floatround(g_RAt[r][2] + 28.0)
	message_begin(MSG_PVS,SVC_TEMPENTITY,at)
	write_byte(TE_BREAKMODEL)
	write_coord(at[0])
	write_coord(at[1])
	write_coord(at[2])
	write_coord(36)
	write_coord(36)
	write_coord(40)
	write_coord(0)
	write_coord(0)
	write_coord(60)
	write_byte(20)
	write_short(g_Gibs)
	write_byte(14)
	write_byte(30)
	write_byte(0x01)        // BREAK_GLASS
	message_end()
}

// every TICK: the work that waits and goes back, the stumps that grow back, the bars of those who stopped
public Tick()
{
	if(!g_Rocks)
		return

	new Float:now = get_gametime(),Float:keep = floatmax(get_pcvar_float(p_Keep),0.0)
	for(new r;r < g_Rocks;r++)
	{
		if(g_RStage[r] >= 4)
		{
			if(g_RBack[r] > 0.0 && now >= g_RBack[r])
				rock_whole(r)
			continue
		}
		if(g_RWork[r] <= 0.0 || now - g_RLast[r] < keep)
			continue

		g_RWork[r] = floatmax(g_RWork[r] - TICK,0.0)
		if(g_RWork[r] <= 0.0)
			for(new id;id <= MAX_PLAYERS;id++)
				g_RBy[r][id] = 0.0
		g_RStage[r] = stage_for(r)
		rock_look(r)
	}

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		new r = g_PRock[id] - 1
		if(r < 0 || now - g_PLast[id] < BEAM_GONE)
			continue

		g_PRock[id] = 0
		if(is_user_connected(id) && g_RStage[r] < 4 && g_RWork[r] > 0.0)
			bar(id,r,now,true)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the items

public _Crystal(id,item)
{
	new k = kind_of_item(item)
	if(k < 0)
		return

	ARP_ClientPrint(id,"%s: the Black Markets of the towns buy it, about $%d each as the market stands.%s",g_KName[k],g_KPrice[k],g_KContra[k] ? " It is smuggled: the police take it and fine you for each." : "")
}

// ARP_H9Wanted (callfunc): whether an item is one of the contraband kinds
public H9Mine_Contraband(item)
{
	new k = kind_of_item(item)
	return k >= 0 && g_KContra[k] ? 1 : 0
}

// ARP_H9Wanted (callfunc): a search's fine for each unit of the item; 0: none of its own
public H9Mine_Fine(item)
{
	new k = kind_of_item(item)
	if(k < 0 || !g_KContra[k])
		return 0

	return k == SPICE ? max(get_pcvar_num(p_SpiceFine),0) : g_KFine[k]
}

// ---------------------------------------------------------------------------------------------------------------------- Spice

public _Spice(id,item)
{
	if(!is_user_alive(id))
		return

	spice_on(id)
}

// a dose starts, or starts again: the screen's gold haze, his health, the time
spice_on(id)
{
	new Float:now = get_gametime(),bool:renewed = g_SpiceUntil[id] > now
	g_SpiceUntil[id] = now + float(clamp(get_pcvar_num(p_SpiceTime),5,3600))

	if(!renewed)
	{
		new Float:most,Float:hp,Float:more
		pev(id,pev_max_health,most)
		if(most <= 0.0)
			most = 100.0
		g_SpiceBase[id] = most
		more = most * float(clamp(get_pcvar_num(p_SpiceHealth),0,100)) / 100.0
		pev(id,pev_health,hp)
		set_pev(id,pev_max_health,most + more)
		set_pev(id,pev_health,hp + more)
	}

	if(g_SpiceSnd)
		emit_sound(id,CHAN_ITEM,SND_SPICE,0.6,ATTN_STATIC,0,PITCH_NORM)
	haze(id,200,150,40,110)
	remove_task(id + TASK_PULSE)
	for(new Float:t = 2.0;t <= 8.0;t += 2.0)
		set_task(t,"SpicePulse",id + TASK_PULSE)
	remove_task(id + TASK_SPICE)
	set_task(g_SpiceUntil[id] - now,"SpiceEnd",id + TASK_SPICE)

	ARP_ClientPrint(id,renewed ? "The Spice burns again: its time starts anew." : "Spice: you feel sharp and hard to hurt.")

	new ret
	ExecuteForward(g_FwdOn,ret,id,renewed ? 1 : 0)
}

public SpicePulse(task)
{
	new id = task - TASK_PULSE
	if(is_user_alive(id) && g_SpiceUntil[id] > 0.0)
		haze(id,200,150,40,70)
}

public SpiceEnd(task)
{
	new id = task - TASK_SPICE
	if(g_SpiceUntil[id] > 0.0)
		spice_off(id)
}

// the dose ends: his most health is what it was, his health no more than that and at least 1
spice_off(id)
{
	if(is_user_alive(id))
	{
		new Float:hp
		pev(id,pev_health,hp)
		set_pev(id,pev_max_health,g_SpiceBase[id])
		if(hp > g_SpiceBase[id])
			set_pev(id,pev_health,floatmax(g_SpiceBase[id],1.0))
		haze(id,90,60,20,60)
		ARP_ClientPrint(id,"The Spice wears off.")
	}
	spice_end(id,false)
}

// what is kept of the dose goes; dead: he died or left, and his health is not touched
spice_end(id,bool:dead)
{
	remove_task(id + TASK_SPICE)
	remove_task(id + TASK_PULSE)
	g_SpiceUntil[id] = 0.0

	new ret
	ExecuteForward(g_FwdOff,ret,id,dead ? 1 : 0)
}

haze(id,r,g,b,alpha)
{
	if(!is_user_connected(id) || is_user_bot(id))
		return

	static msg
	if(!msg)
		msg = get_user_msgid("ScreenFade")
	message_begin(MSG_ONE_UNRELIABLE,msg,_,id)
	write_short(1<<12)
	write_short(1<<10)
	write_short(0x0000)
	write_byte(r)
	write_byte(g)
	write_byte(b)
	write_byte(alpha)
	message_end()
}

public PlayerHurt(victim,inflictor,attacker,Float:damage,bits)
{
	if(damage <= 0.0)
		return HAM_IGNORED

	new Float:now = get_gametime(),Float:f = 1.0
	if(g_SpiceUntil[victim] > now)
		f *= 1.0 - float(clamp(get_pcvar_num(p_SpiceResist),0,90)) / 100.0
	if(attacker >= 1 && attacker <= MAX_PLAYERS && attacker != victim && g_SpiceUntil[attacker] > now)
		f *= 1.0 + float(clamp(get_pcvar_num(p_SpiceDamage),0,100)) / 100.0
	if(f == 1.0)
		return HAM_IGNORED

	SetHamParamFloat(4,damage * f)
	return HAM_HANDLED
}

public PlayerKilled(id,killer,gib)
{
	if(g_SpiceUntil[id] > 0.0)
	{
		set_pev(id,pev_max_health,g_SpiceBase[id])
		spice_end(id,true)
	}
	g_PRock[id] = 0
}

public Float:_SpiceUntil(plugin,params)
{
	new id = get_param(1)
	if(id < 1 || id > MAX_PLAYERS)
		return 0.0

	return g_SpiceUntil[id] > get_gametime() ? g_SpiceUntil[id] : 0.0
}

// callfunc: the whole seconds of his dose that are left, 0 when he is not on Spice
public H9Spice_Left(id)
{
	if(id < 1 || id > MAX_PLAYERS || g_SpiceUntil[id] <= 0.0)
		return 0

	return max(floatround(g_SpiceUntil[id] - get_gametime(),floatround_ceil),0)
}

// ---------------------------------------------------------------------------------------------------------------------- admins

public CmdList(id,level,cid)
{
	if(!cmd_access(id,level,cid,1))
		return PLUGIN_HANDLED

	new Float:now = get_gametime()
	console_print(id,"mining: arp_h9_mining %d, %d crystals on %s",get_pcvar_num(p_On),g_Rocks,g_Map)
	for(new r;r < g_Rocks;r++)
	{
		if(g_RStage[r] >= 4)
			console_print(id,"  %3d %-9s %6.0f %6.0f %6.0f  broken, grows back in %d s%s",r + 1,g_KWord[g_RKind[r]],g_RAt[r][0],g_RAt[r][1],g_RAt[r][2],floatround(g_RBack[r] - now),g_RAdmin[r] ? "  (put by an admin)" : "")
		else
			console_print(id,"  %3d %-9s %6.0f %6.0f %6.0f  work %.1f of %.0f s%s",r + 1,g_KWord[g_RKind[r]],g_RAt[r][0],g_RAt[r][1],g_RAt[r][2],g_RWork[r],g_KTough[g_RKind[r]],g_RAdmin[r] ? "  (put by an admin)" : "")
	}
	for(new k;k < KINDS;k++)
		console_print(id,"  [%s] item %d, $%d, %.0f s, regrow %d s, yield %d-%d, heard %d, contraband %d, fine %d",g_KWord[k],g_KItem[k],g_KPrice[k],g_KTough[k],g_KRegrow[k],g_KYield[k][0],g_KYield[k][1],g_KLoud[k],g_KContra[k],k == SPICE ? get_pcvar_num(p_SpiceFine) : g_KFine[k])

	return PLUGIN_HANDLED
}

public CmdRegrow(id,level,cid)
{
	if(!cmd_access(id,level,cid,1))
		return PLUGIN_HANDLED

	for(new r;r < g_Rocks;r++)
		rock_whole(r)
	console_print(id,"mining: the %d crystals of %s are whole again",g_Rocks,g_Map)

	return PLUGIN_HANDLED
}

public CmdAdd(id,level,cid)
{
	if(!cmd_access(id,level,cid,2) || !id)
		return PLUGIN_HANDLED

	new word[16]
	read_argv(1,word,charsmax(word))
	new k = kind_word(word)
	if(k < 0)
	{
		console_print(id,"mining: quartz, azurite, verdite, aurite, pyrope, voidstone or spice")
		return PLUGIN_HANDLED
	}
	if(!get_pcvar_num(p_On))
	{
		console_print(id,"mining: arp_h9_mining is 0")
		return PLUGIN_HANDLED
	}
	// the models are precached only on a map whose crystals.ini has their kind
	if(k == SPICE ? !g_HasSpice : !g_HasCrystal)
	{
		console_print(id,"mining: this map has no %s in configs\arp\maps\%s\crystals.ini, so its model was not loaded: add a line there and change the map",k == SPICE ? "spice" : "crystal",g_Map)
		return PLUGIN_HANDLED
	}

	new Float:from[3],Float:to[3],Float:ofs[3],Float:ang[3],Float:at[3]
	pev(id,pev_origin,from)
	pev(id,pev_view_ofs,ofs)
	pev(id,pev_v_angle,ang)
	engfunc(EngFunc_MakeVectors,ang)
	global_get(glb_v_forward,to)
	for(new i;i < 3;i++)
	{
		from[i] += ofs[i]
		to[i] = from[i] + to[i] * 400.0
	}
	engfunc(EngFunc_TraceLine,from,to,0,id,0)
	get_tr2(0,TR_vecEndPos,at)

	new r = rock_add(k,at,random_float(0.0,360.0))
	if(r < 0)
	{
		console_print(id,"mining: no more can stand on this map")
		return PLUGIN_HANDLED
	}
	g_RAdmin[r] = true
	console_print(id,"mining: a %s stands at %.0f %.0f %.0f until the map changes. For good: crystal %s %.0f %.0f %.0f in the map's crystals.ini",g_KName[k],g_RAt[r][0],g_RAt[r][1],g_RAt[r][2],g_KWord[k],g_RAt[r][0],g_RAt[r][1],g_RAt[r][2])

	return PLUGIN_HANDLED
}

public CmdReload()
{
	kinds_read()
	server_print("mining: configs\arp\crystals.ini read again")

	return PLUGIN_HANDLED
}
