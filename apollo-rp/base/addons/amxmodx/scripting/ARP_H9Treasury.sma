#include <amxmodx>
#include <engine>
#include <fakemeta>
#include <sqlx>
#include <ApolloRP>
#include <ApolloRP_VGui>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Siege>
#include <ApolloRP_H9Treasury>

// H9: ARP_H9Treasury -- the treasury console of each town, and the taxes that fill the treasuries (docs\ARP_TREASURY.txt).
//
// THE MONEY is ARP_PropertyTax's: one row of the table arp_h9_treasury for each town (arp_h9_tax_treasury 1). This plugin never keeps a balance of its own: it reads it (H9Tax_Balance),
// takes from it in one statement that takes only what is there (H9Tax_Debit), adds to it (H9Tax_Credit) and writes what the officers did to its log (H9Tax_Log, the table arp_h9_treaslog).
//
// A CONSOLE is two entities at the spot of the `treasury` line of a [town] section of the map's siege.ini (treasury "<x y z>" <angle> "<name>": a standing origin, floor + 36, the way its
// front looks, its name), made while arp_h9_treasury is on and removed within a second of arp_h9_treasury 0. THE BODY is an ARP NPC with the invisible model of the bank terminals, a little
// in front of the console, which the core reaches when a player presses the use key within 100 units of it and in sight, and which carries the console's name on its plaque. THE PROP is the
// console itself (models\arp\treasury.mdl), standing on the floor, solid, under a soft gold shell, in the skin of the town's holder (0 neutral, 1 the Republic, 2 the Insurrection,
// 3 the Proletarians; a player-made faction 0). Nothing can damage either. A town with no `treasury` line has no console; a missing model leaves the body alone, which still works.
//
// WHO USES IT: the officers of the side or faction that holds the town, by the one rule of include\ApolloRP_H9Treasury.inc (h9_town_officer, which /seize uses too). Anyone else is told
// "Only the officers of <holder>, who hold <town>, can open the treasury." While the town is in siege the console does nothing but say so. Every act asks again: the officer, the siege, his
// distance from the console.
//
// WHAT AN OFFICER DOES (an H9 panel, the classic text menu on any other game: ApolloRP_VGui.inc): withdraw into his bank and deposit from it (an amount, all, or one he types); pay a bonus
// to every member of the holder who is in the game and loaded, so much each or the whole treasury split evenly; for a player-made faction with the right FACTION_BANK, move money between
// the treasury and the faction's bank both ways (ARP_H9Factions); make the town the holder's capital; set the holder's tax rates; read the last ten lines of the log.
//
// THE RATES belong to the holder, a side (1 the Republic, 2 the Insurrection, 3 the Proletarians, ARP_H9_SIDE_BASE + a player-made faction), in the table arp_h9_taxrates
// (tbl, side, sales, stall, pay, capital): every town it holds has them, and a town that changes hands has the new holder's at once. A side without a row has the defaults of arp.cfg
// (arp_h9_treasury_sales, ARP_H9Stalls' arp_h9_stalls_tax, arp_h9_treasury_pay) and no capital. Each is clamped by its cvar _max. SALES: a trade with a salesman (ARP_NPCs) or the Dock
// Master (ARP_H9Ships) in the town; on top of the price when the player buys, taken off when he sells. STALL: the part of a stall's sale (ARP_H9Stalls) that goes to the town, in place of
// arp_h9_stalls_tax. PAY: the part of each paycheck (ARP_Core) of the holder's people that goes to its CAPITAL, one town it holds (a member of a player-made faction pays his faction's, whatever his job; anybody else his side's); no capital, no pay tax. A holder that loses its
// capital has another of its towns as capital, or none. The officers set them at a console or from their menus (H9Treasury_RatesMenu: /menu, the faction's menu).
//
// arp_h9_treasury 0 (the default) is stock: no console, no sales or pay tax, and the stalls take arp_h9_stalls_tax. A map without siege towns (ARP_Siege idles) is the same.

#pragma dynamic 16384

#define TR_TOWNS      8         // consoles of one siege.ini
#define TR_KEY        8         // a town's key: 7 characters and the end, as ARP_Siege keeps it
#define TR_NAME       33        // a console's name: 32 characters, the most an NPC's name holds
#define TR_LINE       256       // a line of siege.ini is read this many characters at a time
#define TR_SIDES      64        // sides whose rates are kept
#define TR_POLL       1.0
#define TR_TASK_POLL  7901
#define TR_STAND      36.0      // a standing origin is this far above the floor
#define TR_FRONT      24.0      // the body stands this far in front of the console, so that the console does not hide it from the core's look
#define TR_MAX_BANK   2000000000
#define TR_LEDGER     10        // lines of the log on its page
#define TR_FAC_STEP   1000      // the amount of the faction bank's first rows
#define TR_RETRY      60.0      // seconds before the rates are read again after the database failed

enum
{
	A_NONE = 0,
	A_EXIT,
	A_MAIN,
	A_OUT,
	A_IN,
	A_BONUS,
	A_FAC,
	A_CAPHERE,
	A_RATES,
	A_LEDGER,
	A_TAKE,                 // arg: the amount, -1 all
	A_PUT,
	A_GIVE,                 // arg: each, -1 the treasury split
	A_FIN,                  // into the faction's bank
	A_FOUT,                 // out of it
	A_TYPE,                 // arg: the question (ASK_*)
	A_RATE,                 // arg: the kind of tax
	A_CAPS,
	A_CAPSET                // arg: the town's index, -1 none
}

enum
{
	ASK_NONE = 0,
	ASK_TAKE,
	ASK_PUT,
	ASK_GIVE,
	ASK_FIN,
	ASK_FOUT,
	ASK_SALES,
	ASK_STALL,
	ASK_PAY
}

new const g_Steps[] = {100,1000,10000}            // the amounts of the rows of Withdraw and Deposit
new const g_Each[] = {100,500,1000}               // and of the bonus, each
new const g_KindName[H9TR_KINDS][] = {"Sales tax","Stall tax","Pay tax"}
new const g_KindWord[H9TR_KINDS][] = {"sales","stall","pay"}

new g_BodyModel[] = "models/player/Invisible/invisible.mdl"
new g_PropModel[] = "models/arp/treasury.mdl"
new g_PropClass[] = "h9_treasury"
new g_MenuName[] = "ARP_TreasuryMenu"
new g_Handler[] = "ConsoleUse"
new g_NoProperty[] = ""

new p_On                                        // arp_h9_treasury
new p_Sales                                     // arp_h9_treasury_sales: a holder's sales tax until its officers set one
new p_Pay                                       // arp_h9_treasury_pay
new p_SalesMax                                  // arp_h9_treasury_sales_max, _stall_max, _pay_max
new p_StallMax
new p_PayMax

// the consoles of siege.ini, in its order, and their entities while they stand
new g_Cons
new g_CKey[TR_TOWNS][TR_KEY]
new Float:g_COrigin[TR_TOWNS][3]
new Float:g_CAngle[TR_TOWNS]
new g_CName[TR_TOWNS][TR_NAME]
new g_Body[TR_TOWNS]
new g_Prop[TR_TOWNS]
new g_Skin[TR_TOWNS]
new g_Built
new g_BodyOk
new g_PropOk
new g_Ready
new g_NoSiege

// the rates of each side (arp_h9_taxrates); -1 in a cell: the default
new g_RNum
new g_RSide[TR_SIDES]
new g_RRate[TR_SIDES][H9TR_KINDS]
new g_RCap[TR_SIDES][TR_KEY]
new g_RatesLoaded
new Float:g_RatesRetry
new g_PropTable[64]

// what the taxes have brought since the map began, by kind, and what could not be credited
new g_Credited[H9TR_KINDS]
new g_Lost[H9TR_KINDS]
new g_LostSaid

// each player's menu: the console he stands at (-1 none: the rates from a faction's menu), its town, the side he acts for, the question he was asked, the keys
new g_MCon[MAX_PLAYERS + 1] = {-1,...}
new g_MTown[MAX_PLAYERS + 1][TR_KEY]
new g_MSide[MAX_PLAYERS + 1]
new g_Ask[MAX_PLAYERS + 1]
new g_Act[MAX_PLAYERS + 1][10]
new g_Arg[MAX_PLAYERS + 1][10]
new g_Seq[MAX_PLAYERS + 1]

// the menu being built
new g_MText[1024]
new g_MLen
new g_MKeys
new g_MRow

// ---------------------------------------------------------------------------------------------------------------------- start

public plugin_natives()
	set_native_filter("tr_NativeFilter")

// The plugin loads without ARP_Siege: its natives answer 0 and the plugin idles (no console, no tax)
public tr_NativeFilter(const name[],index,trap)
{
	#pragma unused index

	if(equal(name,"ARP_H9_Siege",12) || equal(name,"ARP_H9_Town",11))
	{
		g_NoSiege = 1

		return PLUGIN_HANDLED
	}

	return trap ? PLUGIN_CONTINUE : PLUGIN_HANDLED
}

public plugin_precache()
{
	arpvgui_precache()

	if(g_NoSiege)
		return

	g_BodyOk = tr_precache(g_BodyModel,"no console is made")
	g_PropOk = tr_precache(g_PropModel,"the consoles stand without their model")
}

tr_precache(const file[],const without[])
{
	if(!file_exists(file))
	{
		log_amx("[ARP] treasury: %s is missing: %s",file,without)

		return 0
	}

	precache_model(file)

	return 1
}

public plugin_init()
{
	arpvgui_init("arptreas")

	// arp_h9_treasury 1: the consoles stand and the sales and pay taxes are taken, at the rates each holder sets (0: none of it; the stalls take arp_h9_stalls_tax)
	p_On = register_cvar("arp_h9_treasury","0")
	// the rates of a holder whose officers have set none (the stall's is arp_h9_stalls_tax), and the most each may be, in per cent
	p_Sales = register_cvar("arp_h9_treasury_sales","5")
	p_Pay = register_cvar("arp_h9_treasury_pay","5")
	p_SalesMax = register_cvar("arp_h9_treasury_sales_max","25")
	p_StallMax = register_cvar("arp_h9_treasury_stall_max","50")
	p_PayMax = register_cvar("arp_h9_treasury_pay_max","30")

	register_menucmd(register_menuid(g_MenuName),1023,"MenuKey")
	register_clcmd("arp_treasury_amount","CmdTyped")

	ARP_AddCommand("arp_h9_treasury_dump","(ADMIN) Shows the treasuries' consoles, the tax rates of each holder and what the taxes have brought since the map began")
	register_concmd("arp_h9_treasury_dump","CmdDump",_,"- the treasuries: consoles, rates, taxes")

	set_task(TR_POLL,"TrPoll",TR_TASK_POLL,_,_,"b")
}

public ARP_Init()
{
	ARP_RegisterPlugin("Treasury",ARP_VERSION,"H9","The treasury console of each town and the taxes that fill it: sales, stalls and pay")
	ARP_RegisterEvent("Menu_Display","EventMenu")

	if(g_NoSiege)
	{
		log_amx("[ARP] treasury: ARP_Siege is not loaded: ARP_H9Treasury idles")

		return
	}

	tr_ini_read()

	g_Ready = 1
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	tr_clear()
	remove_task(TR_TASK_POLL)

	pause("d")
}

public client_putinserver(id)
	tr_forget(id)

public client_disconnected(id)
	tr_forget(id)

tr_forget(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	g_MCon[id] = -1
	g_MTown[id][0] = 0
	g_MSide[id] = 0
	g_Ask[id] = ASK_NONE
	g_Seq[id]++
	arrayset(g_Act[id],A_NONE,10)
}

// the treasury works: the switch, and the map has towns
bool:tr_on()
	return !g_NoSiege && g_Ready && get_pcvar_num(p_On) != 0 && ARP_H9_TownCount() > 0

// ---------------------------------------------------------------------------------------------------------------------- siege.ini

stock bool:tr_is_num(const s[])
{
	new i,digits

	if(s[i] == '-' || s[i] == '+')
		i++

	for(;s[i];i++)
	{
		if(s[i] >= '0' && s[i] <= '9')
			digits++
		else if(s[i] != '.')
			return false
	}

	return digits > 0
}

// the `treasury` lines of the [town] sections; every other section and key is another plugin's and is left alone
tr_ini_read()
{
	new File = ARP_FileOpen("siege.ini","r")
	if(!File)
		return

	new Line[TR_LINE],Key[32],V1[64],V2[16],V3[64],Kind[16],SectKey[16],Town[TR_KEY],X[16],Y[16],Z[16]
	new Num,Len,LineNo,c,bool:InTown

	while(!feof(File))
	{
		Line[0] = 0
		fgets(File,Line,TR_LINE - 1)
		Len = strlen(Line)
		LineNo++

		if(Len >= TR_LINE - 2 && Line[Len - 1] != '^n')
			continue

		trim(Line)
		if(!Line[0] || Line[0] == ';')
			continue

		if(Line[0] == '[')
		{
			InTown = false

			new End = contain(Line,"]")
			if(End < 2)
				continue

			Line[End] = 0
			Kind[0] = 0
			SectKey[0] = 0
			parse(Line[1],Kind,15,SectKey,15)

			if(equali(Kind,"town") && SectKey[0] && strlen(SectKey) < TR_KEY)
			{
				InTown = true
				copy(Town,TR_KEY - 1,SectKey)
				strtolower(Town)
			}

			continue
		}

		if(!InTown)
			continue

		Key[0] = 0
		V1[0] = 0
		V2[0] = 0
		V3[0] = 0
		Num = parse(Line,Key,31,V1,63,V2,15,V3,63) - 1

		if(!equali(Key,"treasury"))
			continue

		X[0] = 0
		Y[0] = 0
		Z[0] = 0
		if(Num < 3 || !V3[0] || parse(V1,X,15,Y,15,Z,15) != 3 || !tr_is_num(X) || !tr_is_num(Y) || !tr_is_num(Z) || !tr_is_num(V2))
		{
			log_amx("[ARP] treasury: siege.ini line %d, the treasury of [town %s] needs a ^"x y z^", an angle and a name: ignored",LineNo,Town)
			continue
		}

		for(c = 0;c < g_Cons;c++)
			if(equali(g_CKey[c],Town))
				break

		if(c < g_Cons || g_Cons >= TR_TOWNS)
		{
			log_amx("[ARP] treasury: siege.ini line %d, a second treasury for [town %s], or too many: ignored",LineNo,Town)
			continue
		}

		copy(g_CKey[g_Cons],TR_KEY - 1,Town)
		g_COrigin[g_Cons][0] = str_to_float(X)
		g_COrigin[g_Cons][1] = str_to_float(Y)
		g_COrigin[g_Cons][2] = str_to_float(Z)
		g_CAngle[g_Cons] = str_to_float(V2)

		// no "%" reaches a client: TS's client reads a centre print's text as a printf format
		new i,j
		for(i = 0;V3[i] && j < TR_NAME - 1;i++)
			if(V3[i] != '%')
				g_CName[g_Cons][j++] = V3[i]

		g_CName[g_Cons][j] = 0
		g_Cons++
	}

	fclose(File)
}

// ---------------------------------------------------------------------------------------------------------------------- the consoles

stock bool:tr_is(ent,const cls[])
{
	if(ent <= 0 || !is_valid_ent(ent))
		return false

	new Have[20]
	entity_get_string(ent,EV_SZ_classname,Have,19)

	return bool:equal(Have,cls)
}

stock bool:tr_is_body(c)
{
	if(c < 0 || c >= g_Cons || !tr_is(g_Body[c],"arp_npc"))
		return false

	new Have[TR_NAME]
	entity_get_string(g_Body[c],EV_SZ_noise1,Have,TR_NAME - 1)

	return bool:equal(Have,g_CName[c])
}

// the skin of a holder: 1 the Republic, 2 the Insurrection, 3 the Proletarians, 0 anybody else
tr_skin_of(holder)
	return holder >= ARP_H9_HOLDER_MSR && holder <= ARP_H9_HOLDER_PRO ? holder : 0

tr_build()
{
	g_Built = 1

	if(!g_BodyOk)
		return

	new made,Float:At[3],Float:Floor[3],Float:Yaw

	for(new c;c < g_Cons;c++)
	{
		g_Body[c] = 0
		g_Prop[c] = 0
		g_Skin[c] = -1

		// the body stands in front of the console, along the way its front looks
		Yaw = g_CAngle[c]
		At[0] = g_COrigin[c][0] + TR_FRONT * floatcos(Yaw,degrees)
		At[1] = g_COrigin[c][1] + TR_FRONT * floatsin(Yaw,degrees)
		At[2] = g_COrigin[c][2]

		g_Body[c] = ARP_RegisterNpc(g_CName[c],At,Yaw,g_BodyModel,g_Handler,0,g_NoProperty)

		if(g_Body[c] <= 0 || !is_valid_ent(g_Body[c]))
		{
			g_Body[c] = 0
			log_amx("[ARP] treasury: the console of %s could not be made",g_CKey[c])

			continue
		}

		Floor[0] = g_COrigin[c][0]
		Floor[1] = g_COrigin[c][1]
		Floor[2] = g_COrigin[c][2] - TR_STAND

		if(g_PropOk)
			g_Prop[c] = tr_make_prop(c,Floor)

		tr_look(c)
		made++
	}

	log_amx("[ARP] treasury: consoles made: %d of %d",made,g_Cons)
}

tr_make_prop(c,const Float:Floor[3])
{
	new Ent = create_entity("info_target")
	if(!Ent)
		return 0

	new Float:Angles[3]
	Angles[1] = g_CAngle[c]

	entity_set_string(Ent,EV_SZ_classname,g_PropClass)
	entity_set_model(Ent,g_PropModel)
	entity_set_origin(Ent,Floor)
	entity_set_vector(Ent,EV_VEC_angles,Angles)
	entity_set_int(Ent,EV_INT_movetype,MOVETYPE_NONE)
	entity_set_int(Ent,EV_INT_solid,SOLID_BBOX)
	entity_set_size(Ent,Float:{-16.0,-16.0,0.0},Float:{16.0,16.0,56.0})
	entity_set_float(Ent,EV_FL_takedamage,DAMAGE_NO)
	entity_set_int(Ent,EV_INT_sequence,0)
	entity_set_float(Ent,EV_FL_framerate,1.0)
	entity_set_float(Ent,EV_FL_animtime,get_gametime())

	// a soft gold shell
	set_rendering(Ent,kRenderFxGlowShell,255,196,80,kRenderNormal,6)

	return Ent
}

// the skin of console c follows its town's holder
tr_look(c)
{
	new skin = tr_skin_of(ARP_H9_TownHolder(g_CKey[c]))

	if(skin == g_Skin[c] || !tr_is(g_Prop[c],g_PropClass))
		return

	g_Skin[c] = skin
	entity_set_int(g_Prop[c],EV_INT_skin,skin)
}

tr_clear()
{
	new had = g_Built

	for(new c;c < g_Cons;c++)
	{
		if(tr_is_body(c))
			remove_entity(g_Body[c])

		if(tr_is(g_Prop[c],g_PropClass))
			remove_entity(g_Prop[c])

		g_Body[c] = 0
		g_Prop[c] = 0
		g_Skin[c] = -1
	}

	g_Built = 0

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_MCon[id] >= 0)
			tr_forget(id)

	if(had)
		log_amx("[ARP] treasury: consoles removed (arp_h9_treasury 0)")
}

// once a second: the switch, and the look of each console
public TrPoll()
{
	if(g_NoSiege || !g_Ready)
		return

	if(!get_pcvar_num(p_On))
	{
		if(g_Built)
			tr_clear()

		return
	}

	if(!g_Built)
		tr_build()

	for(new c;c < g_Cons;c++)
		if(g_Body[c])
			tr_look(c)
}

// ---------------------------------------------------------------------------------------------------------------------- the towns and the holders

// the index of a town of siege.ini (ARP_Siege's order), -1 none
tr_town_index(const town[])
{
	new key[TR_KEY]

	for(new i,n = ARP_H9_TownCount();i < n;i++)
	{
		ARP_H9_TownKey(i,key,TR_KEY - 1)

		if(equali(key,town))
			return i
	}

	return -1
}

tr_town_name(const town[],out[],len)
{
	if(!town[0])
		copy(out,len,"none")
	else if(!ARP_H9_TownName(town,out,len))
		copy(out,len,town)
}

// a holder as a line names it, without "the": "Middle Sea Republic", or a faction's title
tr_holder_short(holder,out[],len)
{
	new name[64]
	h9_holder_name(holder,name,charsmax(name))
	if(equali(name,"the ",4))
		copy(out,len,name[4])
	else
		copy(out,len,name)
}

// whether he is one of the holder's people: a member of the faction, or of the side
bool:tr_member(id,holder)
{
	if(holder > ARP_H9_SIDE_BASE)
		return ARP_H9_FactionOf(id) == holder - ARP_H9_SIDE_BASE

	return ARP_H9_SideOf(id) == holder
}

// the holder's people who are in the game and loaded: their number, and their ids in out
tr_members(holder,out[MAX_PLAYERS])
{
	new n

	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(is_user_connected(p) && !is_user_bot(p) && ARP_PlayerReady(p) && tr_member(p,holder))
			out[n++] = p

	return n
}

// the side whose rates he sets, 0 none: an officer line of the Republic or the Insurrection, a faction's leader or rank with the right FACTION_TOWN, the claimant of a town the Proletarians hold
tr_officer_side(id)
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || !ARP_PlayerReady(id))
		return 0

	if(h9_plugin_runs("ARP_H9Ranks.amxx") && callfunc_begin("H9Rank_OfficerLine","ARP_H9Ranks.amxx") == 1)
	{
		callfunc_push_int(id)

		new side = callfunc_end()
		if(side == ARP_H9_HOLDER_MSR || side == ARP_H9_HOLDER_INS)
			return side
	}

	new f = ARP_H9_FactionOf(id)
	if(f > 0 && (ARP_H9_FactionRights(id) & FACTION_TOWN))
		return ARP_H9_SIDE_BASE + f

	new key[TR_KEY]
	for(new i,n = ARP_H9_TownCount();i < n;i++)
	{
		ARP_H9_TownKey(i,key,TR_KEY - 1)

		if(ARP_H9_TownHolder(key) == ARP_H9_HOLDER_PRO && h9_town_officer(id,ARP_H9_HOLDER_PRO,key))
			return ARP_H9_HOLDER_PRO
	}

	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- the money (ARP_PropertyTax)

tr_balance(const town[])
{
	if(!h9_plugin_runs(H9TR_TAXPLUGIN) || callfunc_begin("H9Tax_Balance",H9TR_TAXPLUGIN) != 1)
		return -1

	callfunc_push_str(town,false)

	return callfunc_end()
}

tr_debit(const town[],amount)
{
	if(!h9_plugin_runs(H9TR_TAXPLUGIN) || callfunc_begin("H9Tax_Debit",H9TR_TAXPLUGIN) != 1)
		return -1

	callfunc_push_str(town,false)
	callfunc_push_int(amount)

	return callfunc_end()
}

tr_credit(const town[],amount)
{
	if(amount < 1 || !h9_plugin_runs(H9TR_TAXPLUGIN) || callfunc_begin("H9Tax_Credit",H9TR_TAXPLUGIN) != 1)
		return 0

	callfunc_push_str(town,false)
	callfunc_push_int(amount)

	return callfunc_end()
}

// a line of the treasury's log: who did what, for how much
tr_log(const town[],id,const what[],amount)
{
	new who[32]

	if(id > 0)
		get_user_name(id,who,31)
	else
		copy(who,31,"(server)")

	if(!h9_plugin_runs(H9TR_TAXPLUGIN) || callfunc_begin("H9Tax_Log",H9TR_TAXPLUGIN) != 1)
	{
		log_amx("[ARP] treasury of %s: %s %s ($%d)",town,who,what,amount)

		return
	}

	callfunc_push_str(town,false)
	callfunc_push_str(who,false)
	callfunc_push_str(what,false)
	callfunc_push_int(amount)
	callfunc_end()
}

// what a faction's bank holds (ARP_H9Factions), -1 not known
tr_fac_bank(num)
{
	if(!h9_plugin_runs("ARP_H9Factions.amxx") || callfunc_begin("H9Factions_Bank","ARP_H9Factions.amxx") != 1)
		return -1

	callfunc_push_int(num)

	return callfunc_end()
}

// ---------------------------------------------------------------------------------------------------------------------- the rates

tr_rates_load()
{
	if(g_RatesLoaded || get_gametime() < g_RatesRetry || ARP_SqlHandle() == Empty_Handle)
		return

	ARP_GetTable(PROPERTIES,g_PropTable,63)

	new err,why[128],Handle:db = SQL_Connect(ARP_SqlHandle(),err,why,127)
	if(db == Empty_Handle || err)
	{
		log_amx("[ARP] treasury: the tax rates cannot be read now (%s): the defaults hold",why)
		g_RatesRetry = get_gametime() + TR_RETRY

		return
	}

	new query[300],tbl[140],Handle:st

	if(ARP_SqlMode() == MYSQL)
		formatex(query,299,"CREATE TABLE IF NOT EXISTS %s (tbl VARCHAR(66),side INT(11),sales INT(11),stall INT(11),pay INT(11),capital VARCHAR(8),UNIQUE KEY (tbl,side))",H9TR_RATE_TABLE)
	else
		formatex(query,299,"CREATE TABLE IF NOT EXISTS %s (tbl VARCHAR(66),side INT(11),sales INT(11),stall INT(11),pay INT(11),capital VARCHAR(8),UNIQUE (tbl,side))",H9TR_RATE_TABLE)

	st = SQL_PrepareQuery(db,"%s",query)
	new bool:ok = SQL_Execute(st) != 0
	if(!ok)
		SQL_QueryError(st,why,127)
	SQL_FreeHandle(st)

	if(ok)
	{
		copy(tbl,139,g_PropTable)
		ARP_SqlEscape(tbl,139)
		formatex(query,299,"SELECT side,sales,stall,pay,capital FROM %s WHERE tbl='%s'",H9TR_RATE_TABLE,tbl)
		st = SQL_PrepareQuery(db,"%s",query)
		ok = SQL_Execute(st) != 0

		if(ok)
		{
			g_RNum = 0
			while(SQL_MoreResults(st) && g_RNum < TR_SIDES)
			{
				new r = g_RNum++
				g_RSide[r] = SQL_ReadResult(st,0)
				for(new k;k < H9TR_KINDS;k++)
					g_RRate[r][k] = SQL_ReadResult(st,1 + k)
				SQL_ReadResult(st,4,g_RCap[r],TR_KEY - 1)
				SQL_NextRow(st)
			}
		}
		else
			SQL_QueryError(st,why,127)

		SQL_FreeHandle(st)
	}

	SQL_FreeHandle(db)

	if(!ok)
	{
		log_amx("[ARP] treasury: the tax rates cannot be read now (%s): the defaults hold",why)
		g_RatesRetry = get_gametime() + TR_RETRY

		return
	}

	g_RatesLoaded = 1
}

tr_rate_row(side)
{
	tr_rates_load()

	for(new r;r < g_RNum;r++)
		if(g_RSide[r] == side)
			return r

	return -1
}

tr_rate_max(kind)
{
	switch(kind)
	{
		case H9TR_SALES: return clamp(get_pcvar_num(p_SalesMax),0,100)
		case H9TR_STALL: return clamp(get_pcvar_num(p_StallMax),0,50)
	}

	return clamp(get_pcvar_num(p_PayMax),0,100)
}

tr_rate_default(kind)
{
	switch(kind)
	{
		case H9TR_SALES: return get_pcvar_num(p_Sales)
		case H9TR_STALL: return cvar_exists("arp_h9_stalls_tax") ? get_cvar_num("arp_h9_stalls_tax") : 5
	}

	return get_pcvar_num(p_Pay)
}

// a side's rate of a kind of tax, clamped by its _max
tr_rate(side,kind)
{
	new r = tr_rate_row(side),v = r >= 0 && g_RRate[r][kind] >= 0 ? g_RRate[r][kind] : tr_rate_default(kind)

	return clamp(v,0,tr_rate_max(kind))
}

// a side's capital, "" none; a capital the side no longer holds is none
tr_capital(side,out[],len)
{
	new r = tr_rate_row(side)

	out[0] = 0

	if(r >= 0 && g_RCap[r][0] && tr_town_index(g_RCap[r]) >= 0 && ARP_H9_TownHolder(g_RCap[r]) == side)
		copy(out,len,g_RCap[r])
}

// writes a side's row (made with the defaults first when it has none): true when it was written
bool:tr_rate_save(side,kind,value,const capital[],bool:setcap)
{
	tr_rates_load()

	if(!g_RatesLoaded)
		return false

	new r = tr_rate_row(side)
	if(r < 0)
	{
		if(g_RNum >= TR_SIDES)
			return false

		r = g_RNum++
		g_RSide[r] = side
		for(new k;k < H9TR_KINDS;k++)
			g_RRate[r][k] = -1
		g_RCap[r][0] = 0
	}

	if(kind >= 0 && kind < H9TR_KINDS)
		g_RRate[r][kind] = value
	if(setcap)
		copy(g_RCap[r],TR_KEY - 1,capital)

	new err,why[128],Handle:db = SQL_Connect(ARP_SqlHandle(),err,why,127)
	if(db == Empty_Handle || err)
	{
		log_amx("[ARP] treasury: the tax rates of side %d could not be written (%s)",side,why)

		return false
	}

	new query[400],tbl[140],cap[24],Handle:st

	copy(tbl,139,g_PropTable)
	ARP_SqlEscape(tbl,139)
	copy(cap,23,g_RCap[r])
	ARP_SqlEscape(cap,23)
	formatex(query,399,"%s INTO %s (tbl,side,sales,stall,pay,capital) VALUES ('%s',%d,%d,%d,%d,'%s')",ARP_SqlMode() == MYSQL ? "REPLACE" : "INSERT OR REPLACE",H9TR_RATE_TABLE,tbl,side,g_RRate[r][0],g_RRate[r][1],g_RRate[r][2],cap)

	st = SQL_PrepareQuery(db,"%s",query)
	new bool:ok = SQL_Execute(st) != 0
	if(!ok)
	{
		SQL_QueryError(st,why,127)
		log_amx("[ARP] treasury: the tax rates of side %d could not be written (%s)",side,why)
	}
	SQL_FreeHandle(st)
	SQL_FreeHandle(db)

	return ok
}

// ARP_Siege: a town changed hands. It has the new holder's rates at once (they are the holder's); when it was the old holder's capital, the old holder's capital is another town it
// holds, or none
public ARP_H9_TownChanged(const town[],oldfaction,newfaction,claimant)
{
	#pragma unused claimant

	if(!tr_on())
		return

	new r = tr_rate_row(oldfaction)
	if(r < 0 || !equali(g_RCap[r],town))
		return

	new key[TR_KEY],next[TR_KEY]
	for(new i,n = ARP_H9_TownCount();i < n;i++)
	{
		ARP_H9_TownKey(i,key,TR_KEY - 1)

		if(!equali(key,town) && ARP_H9_TownHolder(key) == oldfaction)
		{
			copy(next,TR_KEY - 1,key)
			break
		}
	}

	tr_rate_save(oldfaction,-1,0,next,true)
	log_amx("[ARP] treasury: %s went from side %d to side %d; side %d's capital is now %s",town,oldfaction,newfaction,oldfaction,next[0] ? next : "none")
}

// ---------------------------------------------------------------------------------------------------------------------- the menus

menu_begin(id,const head[])
{
	g_MLen = formatex(g_MText,charsmax(g_MText),"\y%s^n",head)
	g_MKeys = 0
	g_MRow = 0
	g_Ask[id] = ASK_NONE
	arrayset(g_Act[id],A_NONE,10)
	arrayset(g_Arg[id],0,10)
}

menu_line(const fmt[],any:...)
{
	static text[160]
	vformat(text,charsmax(text),fmt,2)
	g_MLen += formatex(g_MText[g_MLen],charsmax(g_MText) - g_MLen,"\w%s^n",text)
}

menu_gap()
	g_MLen += copy(g_MText[g_MLen],charsmax(g_MText) - g_MLen,"^n")

// a row on the next free key, 1 to 9; one that cannot be chosen now (A_NONE) is dim. Two spaces part the row's name from its detail
menu_row(id,act,arg,const fmt[],any:...)
{
	static text[128]
	vformat(text,charsmax(text),fmt,5)
	if(g_MRow >= 9)
		return

	new k = g_MRow++
	if(act != A_NONE)
	{
		g_MKeys |= 1 << k
		g_Act[id][k] = act
		g_Arg[id][k] = arg
	}
	g_MLen += formatex(g_MText[g_MLen],charsmax(g_MText) - g_MLen,act == A_NONE ? "\d%d. %s^n" : "\y%d. \w%s^n",k + 1,text)
}

// the head of menu_begin is the panel's title: none is given here, or the panel would show it twice (h9vgui_menu_from_text)
menu_show(id,const panel[])
{
	g_MKeys |= MENU_KEY_0
	g_Act[id][9] = A_EXIT
	formatex(g_MText[g_MLen],charsmax(g_MText) - g_MLen,"^n\y0. \wClose")
	arpvgui_show_menu(id,g_MKeys,g_MText,-1,g_MenuName,panel)
}

// he still may use the console of his menu: the switch, his life and his reach, an officer of its holder, no siege. Says why not.
bool:tr_console_ok(id)
{
	new c = g_MCon[id]

	if(!tr_on() || c < 0 || c >= g_Cons || !tr_is_body(c) || !is_user_alive(id) || !ARP_NpcDistance(id,g_Body[c]))
		return false

	new town[TR_KEY],name[32]
	copy(town,TR_KEY - 1,g_CKey[c])
	tr_town_name(town,name,31)

	new holder = ARP_H9_TownHolder(town)
	if(!h9_town_officer(id,holder,town))
	{
		tr_refuse(id,holder,name)

		return false
	}

	if(ARP_H9_SiegeOn(town))
	{
		ARP_ClientPrint(id,"%s is in siege: its treasury is shut until the siege is over.",name)

		return false
	}

	g_MSide[id] = holder

	return true
}

tr_refuse(id,holder,const townName[])
{
	new who[64]
	h9_holder_name(holder,who,charsmax(who))
	ARP_ClientPrint(id,"Only the officers of %s, who hold %s, can open the treasury.",who,townName)
}

// the core: a press of the use key on the body of a console
public ConsoleUse(id,ent)
{
	if(!tr_on() || !g_Built || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return

	new c
	for(c = 0;c < g_Cons;c++)
		if(g_Body[c] == ent)
			break

	if(c >= g_Cons || !tr_is_body(c))
		return

	g_MCon[id] = c
	copy(g_MTown[id],TR_KEY - 1,g_CKey[c])

	if(!h9_plugin_runs(H9TR_TAXPLUGIN))
	{
		ARP_ClientPrint(id,"The treasury is closed.")

		return
	}

	if(tr_console_ok(id))
		page_main(id)
}

// the console's first page
page_main(id)
{
	new town[TR_KEY],name[32],title[48],holder = g_MSide[id],who[48],cap[TR_KEY],capName[32],here[MAX_PLAYERS],n,bal

	copy(town,TR_KEY - 1,g_MTown[id])
	tr_town_name(town,name,31)
	tr_holder_short(holder,who,47)
	tr_capital(holder,cap,TR_KEY - 1)
	tr_town_name(cap,capName,31)
	n = tr_members(holder,here)
	bal = tr_balance(town)

	formatex(title,47,"%s Treasury",name)
	menu_begin(id,title)
	if(bal >= 0)
		menu_line("Balance: $%d",bal)
	else
		menu_line("Balance: not known now")
	menu_line("Held by: %s",who)
	if(equali(cap,town))
		menu_line("Capital: yes")
	else if(cap[0])
		menu_line("Capital: %s",capName)
	else
		menu_line("Capital: none, so no pay tax")
	menu_line("Tax: sales %d%%, stall %d%%, pay %d%%",tr_rate(holder,H9TR_SALES),tr_rate(holder,H9TR_STALL),tr_rate(holder,H9TR_PAY))
	menu_gap()
	menu_row(id,bal > 0 ? A_OUT : A_NONE,0,"Withdraw")
	menu_row(id,A_IN,0,"Deposit")
	menu_row(id,n > 0 && bal > 0 ? A_BONUS : A_NONE,0,"Pay a bonus  %d here",n)
	if(holder <= ARP_H9_SIDE_BASE)
		menu_row(id,A_NONE,0,"Faction bank  factions only")
	else if(!(ARP_H9_FactionRights(id) & FACTION_BANK))
		menu_row(id,A_NONE,0,"Faction bank  not your rank")
	else
		menu_row(id,A_FAC,0,"Faction bank")
	if(equali(cap,town))
		menu_row(id,A_NONE,0,"Our capital  this town")
	else
		menu_row(id,A_CAPHERE,0,"Make this our capital")
	menu_row(id,A_RATES,0,"Tax rates")
	menu_row(id,A_LEDGER,0,"Ledger")
	menu_show(id,"arptreas.main")
}

// Withdraw (out true) or Deposit
page_money(id,bool:out)
{
	new bal = tr_balance(g_MTown[id]),bank = max(ARP_GetUserBank(id),0),most = out ? bal : bank,act = out ? A_TAKE : A_PUT

	menu_begin(id,out ? "Withdraw" : "Deposit")
	if(bal >= 0)
		menu_line("Treasury: $%d",bal)
	else
		menu_line("Treasury: not known now")
	menu_line("Your bank: $%d",bank)
	menu_gap()
	for(new s;s < sizeof(g_Steps);s++)
		menu_row(id,g_Steps[s] <= most ? act : A_NONE,g_Steps[s],"$%d",g_Steps[s])
	menu_row(id,most > 0 ? act : A_NONE,-1,"All  $%d",max(most,0))
	menu_row(id,A_TYPE,out ? ASK_TAKE : ASK_PUT,"Type an amount")
	menu_row(id,A_MAIN,0,"Back")
	menu_show(id,out ? "arptreas.out" : "arptreas.in")
}

page_bonus(id)
{
	new holder = g_MSide[id],who[48],here[MAX_PLAYERS],n = tr_members(holder,here),bal = max(tr_balance(g_MTown[id]),0)

	tr_holder_short(holder,who,47)
	menu_begin(id,"Pay a bonus")
	menu_line("To %s here: %d",who,n)
	menu_line("Treasury: $%d",bal)
	menu_gap()
	for(new s;s < sizeof(g_Each);s++)
		menu_row(id,n > 0 && g_Each[s] * n <= bal ? A_GIVE : A_NONE,g_Each[s],"$%d each  $%d",g_Each[s],g_Each[s] * n)
	menu_row(id,n > 0 && bal / max(n,1) > 0 ? A_GIVE : A_NONE,-1,"Split it all  $%d each",n > 0 ? bal / n : 0)
	menu_row(id,n > 0 ? A_TYPE : A_NONE,ASK_GIVE,"Type an amount each")
	menu_row(id,A_MAIN,0,"Back")
	menu_show(id,"arptreas.bonus")
}

page_fac(id)
{
	new holder = g_MSide[id],title[28],bal = max(tr_balance(g_MTown[id]),0),fbank

	if(holder <= ARP_H9_SIDE_BASE)
	{
		page_main(id)

		return
	}

	fbank = max(tr_fac_bank(holder - ARP_H9_SIDE_BASE),0)
	if(!ARP_H9_FactionTitle(holder - ARP_H9_SIDE_BASE,title,charsmax(title)))
		copy(title,charsmax(title),"The faction")

	menu_begin(id,"Faction bank")
	menu_line("Treasury: $%d",bal)
	menu_line("%.20s: $%d",title,fbank)
	menu_gap()
	menu_row(id,bal >= TR_FAC_STEP ? A_FIN : A_NONE,TR_FAC_STEP,"Into the faction bank  $%d",TR_FAC_STEP)
	menu_row(id,bal > 0 ? A_FIN : A_NONE,-1,"Into the faction bank  all")
	menu_row(id,A_TYPE,ASK_FIN,"Into it: type an amount")
	menu_row(id,fbank >= TR_FAC_STEP ? A_FOUT : A_NONE,TR_FAC_STEP,"Out of the faction bank  $%d",TR_FAC_STEP)
	menu_row(id,fbank > 0 ? A_FOUT : A_NONE,-1,"Out of the faction bank  all")
	menu_row(id,A_TYPE,ASK_FOUT,"Out of it: type an amount")
	menu_row(id,A_MAIN,0,"Back")
	menu_show(id,"arptreas.fac")
}

page_rates(id)
{
	new side = g_MSide[id],who[48],cap[TR_KEY],capName[32]

	tr_holder_short(side,who,47)
	tr_capital(side,cap,TR_KEY - 1)
	tr_town_name(cap,capName,31)

	menu_begin(id,"Tax rates")
	menu_line("%s",who)
	menu_line("Sales: added at the salesmen")
	menu_line("Stall: taken off stall sales")
	menu_line("Pay: off pay, to the capital")
	menu_gap()
	for(new k;k < H9TR_KINDS;k++)
		menu_row(id,A_RATE,k,"%s  %d%% (0-%d)",g_KindName[k],tr_rate(side,k),tr_rate_max(k))
	menu_row(id,A_CAPS,0,"Capital  %s",capName)
	if(g_MCon[id] >= 0)
		menu_row(id,A_MAIN,0,"Back")
	menu_show(id,"arptreas.rates")
}

page_caps(id)
{
	new side = g_MSide[id],cap[TR_KEY],capName[32],key[TR_KEY],name[32],held

	tr_capital(side,cap,TR_KEY - 1)
	tr_town_name(cap,capName,31)

	menu_begin(id,"The capital")
	menu_line("Pay tax goes to the capital.")
	menu_line("Now: %s",cap[0] ? capName : "none (no pay tax)")
	menu_gap()
	for(new i,n = ARP_H9_TownCount();i < n;i++)
	{
		ARP_H9_TownKey(i,key,TR_KEY - 1)

		if(ARP_H9_TownHolder(key) != side)
			continue

		held++
		tr_town_name(key,name,31)
		if(equali(key,cap))
			menu_row(id,A_NONE,i,"%s  capital",name)
		else if(equali(key,g_MTown[id]))
			menu_row(id,A_CAPSET,i,"%s  this town",name)
		else
			menu_row(id,A_CAPSET,i,"%s",name)
	}
	if(!held)
		menu_line("Your side holds no town now.")
	menu_row(id,cap[0] ? A_CAPSET : A_NONE,-1,"No capital  no pay tax")
	menu_row(id,A_RATES,0,"Back")
	menu_show(id,"arptreas.capital")
}

// the last lines of the log: asked of the database, shown when it answers
page_ledger(id)
{
	new tbl[140],tw[24],query[300],data[2]

	ARP_GetTable(PROPERTIES,tbl,139)
	ARP_SqlEscape(tbl,139)
	copy(tw,23,g_MTown[id])
	ARP_SqlEscape(tw,23)
	formatex(query,299,"SELECT at,who,what,amount FROM %s WHERE tbl='%s' AND town='%s' ORDER BY at DESC LIMIT %d",H9TR_LOG_TABLE,tbl,tw,TR_LEDGER)

	data[0] = id
	data[1] = ++g_Seq[id]

	if(ARP_SqlHandle() == Empty_Handle)
	{
		ARP_ClientPrint(id,"The ledger cannot be read now.")

		return
	}

	ARP_CleverQuery(ARP_SqlHandle(),"LedgerAnswer",query,data,2)
}

public LedgerAnswer(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || g_Seq[id] != data[1] || !is_user_connected(id) || g_MCon[id] < 0)
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		log_amx("[ARP] treasury: the ledger could not be read (%s)",error)
		ARP_ClientPrint(id,"The ledger cannot be read now.")

		return PLUGIN_CONTINUE
	}

	if(!tr_console_ok(id))
		return PLUGIN_CONTINUE

	new name[32],title[48],when[8],who[32],what[32],at,amount,lines,now = get_systime()

	tr_town_name(g_MTown[id],name,31)
	formatex(title,47,"Ledger: %s",name)
	menu_begin(id,title)
	while(SQL_MoreResults(query))
	{
		at = SQL_ReadResult(query,0)
		SQL_ReadResult(query,1,who,31)
		SQL_ReadResult(query,2,what,31)
		amount = SQL_ReadResult(query,3)
		format_time(when,7,now - at < 72000 ? "%H:%M" : "%m-%d",at)
		if(amount > 0)
			menu_line("%s %.8s %s $%d",when,who,what,amount)
		else
			menu_line("%s %.8s %s",when,who,what)
		lines++
		SQL_NextRow(query)
	}
	if(!lines)
		menu_line("Nothing has been done here yet.")
	menu_gap()
	menu_row(id,A_MAIN,0,"Back")
	menu_show(id,"arptreas.ledger")

	return PLUGIN_CONTINUE
}

public MenuKey(id,key)
{
	if(id < 1 || id > MAX_PLAYERS || key < 0 || key > 9)
		return PLUGIN_HANDLED

	new act = g_Act[id][key],arg = g_Arg[id][key]
	arrayset(g_Act[id],A_NONE,10)

	if(act == A_NONE || act == A_EXIT)
		return PLUGIN_HANDLED

	// the rates from a faction's menu need no console; everything else does
	new bool:console = g_MCon[id] >= 0
	if(console && !tr_console_ok(id))
		return PLUGIN_HANDLED
	if(!console && act != A_RATE && act != A_RATES && act != A_CAPS && act != A_CAPSET)
		return PLUGIN_HANDLED

	switch(act)
	{
		case A_MAIN: page_main(id)
		case A_OUT: page_money(id,true)
		case A_IN: page_money(id,false)
		case A_BONUS: page_bonus(id)
		case A_FAC: page_fac(id)
		case A_CAPHERE: do_capital(id,tr_town_index(g_MTown[id]))
		case A_RATES: if(tr_rates_ok(id)) page_rates(id)
		case A_LEDGER: page_ledger(id)
		case A_TAKE: do_take(id,arg)
		case A_PUT: do_put(id,arg)
		case A_GIVE: do_give(id,arg)
		case A_FIN: do_fac(id,arg,true)
		case A_FOUT: do_fac(id,arg,false)
		case A_TYPE: tr_ask(id,arg)
		case A_RATE: if(tr_rates_ok(id)) tr_ask(id,ASK_SALES + arg)
		case A_CAPS: if(tr_rates_ok(id)) page_caps(id)
		case A_CAPSET: if(tr_rates_ok(id)) do_capital(id,arg)
	}

	return PLUGIN_HANDLED
}

// he still sets the rates of the side of his menu
bool:tr_rates_ok(id)
{
	if(!tr_on())
		return false

	if(g_MCon[id] >= 0)
		return true

	new side = tr_officer_side(id)
	if(!side || side != g_MSide[id])
	{
		ARP_ClientPrint(id,"You no longer set your side's taxes.")

		return false
	}

	return true
}

// a question, answered by typing (messagemode arp_treasury_amount)
tr_ask(id,what)
{
	g_Ask[id] = what

	switch(what)
	{
		case ASK_TAKE: ARP_ClientPrint(id,"Type how much you take out of the treasury.")
		case ASK_PUT: ARP_ClientPrint(id,"Type how much you pay into the treasury from your bank.")
		case ASK_GIVE: ARP_ClientPrint(id,"Type the bonus each member gets.")
		case ASK_FIN: ARP_ClientPrint(id,"Type how much goes from the treasury into the faction's bank.")
		case ASK_FOUT: ARP_ClientPrint(id,"Type how much goes from the faction's bank into the treasury.")
		case ASK_SALES,ASK_STALL,ASK_PAY: ARP_ClientPrint(id,"Type the %s in per cent, 0 to %d.",g_KindWord[what - ASK_SALES],tr_rate_max(what - ASK_SALES))
		default: return
	}

	client_cmd(id,"messagemode arp_treasury_amount")
}

public CmdTyped(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return PLUGIN_HANDLED

	new what = g_Ask[id],text[24]
	g_Ask[id] = ASK_NONE
	read_args(text,charsmax(text))
	remove_quotes(text)
	trim(text)

	if(what == ASK_NONE || !text[0])
		return PLUGIN_HANDLED

	new n = is_str_num(text) && strlen(text) < 10 ? str_to_num(text) : -1
	if(n < 0 || (n == 0 && what < ASK_SALES))
	{
		ARP_ClientPrint(id,"Type an amount, in digits.")

		return PLUGIN_HANDLED
	}

	new bool:console = g_MCon[id] >= 0
	if(what < ASK_SALES ? !console || !tr_console_ok(id) : (console ? !tr_console_ok(id) : !tr_rates_ok(id)))
		return PLUGIN_HANDLED

	switch(what)
	{
		case ASK_TAKE: do_take(id,n)
		case ASK_PUT: do_put(id,n)
		case ASK_GIVE: do_give(id,n)
		case ASK_FIN: do_fac(id,n,true)
		case ASK_FOUT: do_fac(id,n,false)
		default: do_rate(id,what - ASK_SALES,n)
	}

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- what an officer does

// into his bank: an amount, or all (-1)
do_take(id,amount)
{
	new town[TR_KEY],name[32],bank = max(ARP_GetUserBank(id),0)
	copy(town,TR_KEY - 1,g_MTown[id])
	tr_town_name(town,name,31)

	if(amount < 0)
		amount = tr_balance(town)
	if(amount < 1)
	{
		ARP_ClientPrint(id,"The treasury of %s is empty.",name)
		page_main(id)

		return
	}
	if(bank > TR_MAX_BANK - amount)
	{
		ARP_ClientPrint(id,"Your bank account does not hold that much.")

		return
	}

	new got = tr_debit(town,amount)
	if(got < 0)
	{
		ARP_ClientPrint(id,"The treasury cannot be used now. Try again in a moment.")

		return
	}
	if(got < amount)
	{
		ARP_ClientPrint(id,"The treasury of %s holds less than $%d.",name,amount)
		page_money(id,true)

		return
	}

	ARP_SetUserBank(id,bank + amount)
	tr_log(town,id,"took out",amount)
	ARP_ClientPrint(id,"You took $%d out of the treasury of %s into your bank.",amount,name)
	page_main(id)
}

// from his bank: an amount, or all (-1)
do_put(id,amount)
{
	new town[TR_KEY],name[32],bank = max(ARP_GetUserBank(id),0)
	copy(town,TR_KEY - 1,g_MTown[id])
	tr_town_name(town,name,31)

	if(amount < 0)
		amount = bank
	if(amount < 1 || amount > bank)
	{
		ARP_ClientPrint(id,"Your bank account holds $%d.",bank)

		return
	}

	ARP_SetUserBank(id,bank - amount)
	if(tr_credit(town,amount) != amount)
	{
		ARP_SetUserBank(id,bank)
		ARP_ClientPrint(id,"The treasury cannot take that now. Try again in a moment.")

		return
	}

	tr_log(town,id,"put in",amount)
	ARP_ClientPrint(id,"You paid $%d from your bank into the treasury of %s.",amount,name)
	page_main(id)
}

// a bonus to every member of the holder who is here: so much each, or the treasury split evenly (-1)
do_give(id,each)
{
	new town[TR_KEY],name[32],holder = g_MSide[id],here[MAX_PLAYERS],n = tr_members(holder,here),officer[32]
	copy(town,TR_KEY - 1,g_MTown[id])
	tr_town_name(town,name,31)

	if(n < 1)
	{
		ARP_ClientPrint(id,"Nobody of yours is here to be paid.")

		return
	}
	if(each < 0)
		each = max(tr_balance(town),0) / n
	if(each < 1)
	{
		ARP_ClientPrint(id,"The treasury of %s holds too little to share.",name)

		return
	}
	if(each > TR_MAX_BANK / n)
	{
		ARP_ClientPrint(id,"That is too much.")

		return
	}

	new total = each * n,got = tr_debit(town,total)
	if(got < 0)
	{
		ARP_ClientPrint(id,"The treasury cannot be used now. Try again in a moment.")

		return
	}
	if(got < total)
	{
		ARP_ClientPrint(id,"The treasury of %s holds less than $%d.",name,total)
		page_bonus(id)

		return
	}

	get_user_name(id,officer,31)
	new lost
	for(new i;i < n;i++)
	{
		new p = here[i],bank = max(ARP_GetUserBank(p),0)

		// one who left or cannot hold it: his share goes back
		if(!is_user_connected(p) || bank > TR_MAX_BANK - each)
		{
			lost += each
			continue
		}

		ARP_SetUserBank(p,bank + each)
		if(p != id)
			ARP_ClientPrint(p,"%s paid you a bonus of $%d from the treasury of %s. It is in your bank.",officer,each,name)
	}
	if(lost > 0)
		tr_credit(town,lost)

	new what[32]
	formatex(what,31,"bonus, %d x $%d",n,each)
	tr_log(town,id,what,total - lost)
	ARP_ClientPrint(id,"You paid %d of yours a bonus of $%d each, $%d from the treasury of %s.",n,each,total - lost,name)
	page_main(id)
}

// between the treasury and the faction's bank (ARP_H9Factions): into it (in) or out of it, an amount or all (-1)
do_fac(id,amount,bool:in)
{
	new town[TR_KEY],name[32],holder = g_MSide[id]
	copy(town,TR_KEY - 1,g_MTown[id])
	tr_town_name(town,name,31)

	if(holder <= ARP_H9_SIDE_BASE || ARP_H9_FactionOf(id) != holder - ARP_H9_SIDE_BASE || !(ARP_H9_FactionRights(id) & FACTION_BANK))
	{
		ARP_ClientPrint(id,"Only a faction's officers who may take money from its bank can do that.")

		return
	}
	if(!h9_plugin_runs("ARP_H9Factions.amxx"))
	{
		ARP_ClientPrint(id,"The faction's bank cannot be reached now.")

		return
	}

	if(amount < 0)
		amount = in ? tr_balance(town) : tr_fac_bank(holder - ARP_H9_SIDE_BASE)
	if(amount < 1)
	{
		ARP_ClientPrint(id,"There is nothing to move.")

		return
	}

	if(in)
	{
		new got = tr_debit(town,amount)
		if(got < 0)
		{
			ARP_ClientPrint(id,"The treasury cannot be used now. Try again in a moment.")

			return
		}
		if(got < amount)
		{
			ARP_ClientPrint(id,"The treasury of %s holds less than $%d.",name,amount)

			return
		}

		new done = tr_fac_move(id,amount,town)
		if(done < 1)
		{
			// refused (he was told why): the money goes back
			tr_credit(town,amount)

			return
		}

		tr_log(town,id,"to faction bank",amount)
		if(done == 2)
			ARP_ClientPrint(id,"$%d is on its way from the treasury of %s to the faction's bank.",amount,name)
	}
	else
	{
		new done = tr_fac_move(id,-amount,town)
		if(done < 1)
			return

		// the central books: the money comes to his bank when they answer, and ARP_H9Factions gives it to the treasury then (H9Treasury_Back)
		if(done == 2)
		{
			ARP_ClientPrint(id,"$%d is on its way from the faction's bank to the treasury of %s.",amount,name)

			return
		}

		if(tr_credit(town,amount) != amount)
		{
			// the treasury cannot take it: it goes back to the faction's bank
			tr_fac_move(id,amount,town)
			ARP_ClientPrint(id,"The treasury cannot take that now. Try again in a moment.")

			return
		}

		tr_log(town,id,"from faction bank",amount)
	}

	page_fac(id)
}

// ARP_H9Factions: amount > 0 into the faction's bank (the treasury has given it), < 0 out of it. 1 done, 2 on its way (the central books), 0 refused (he was told)
tr_fac_move(id,amount,const town[])
{
	if(callfunc_begin("H9Factions_Treasury","ARP_H9Factions.amxx") != 1)
		return 0

	callfunc_push_int(id)
	callfunc_push_int(amount)
	callfunc_push_str(town,false)

	return callfunc_end()
}

// ARP_H9Factions, the central books: money of a move with the faction's bank that is in the officer's bank now goes to the treasury (a move into the faction's bank that was refused, a move
// out of it that was made). Returns what went
public H9Treasury_Back(id,amount,const town[])
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || amount < 1 || !town[0])
		return 0

	new bank = max(ARP_GetUserBank(id),0),n = min(amount,bank),name[32]
	tr_town_name(town,name,31)

	if(n < 1)
	{
		log_amx("[ARP] treasury: $%d for the treasury of %s was no longer in the bank of %d",amount,town,id)

		return 0
	}

	ARP_SetUserBank(id,bank - n)
	if(tr_credit(town,n) != n)
	{
		ARP_SetUserBank(id,bank)
		log_amx("[ARP] treasury: $%d for the treasury of %s stays in the bank of player %d: the treasury could not take it",n,town,id)
		ARP_ClientPrint(id,"The treasury could not take the $%d: it is in your bank.",n)

		return 0
	}

	tr_log(town,id,"from faction bank",n)
	ARP_ClientPrint(id,"$%d went to the treasury of %s.",n,name)

	return n
}

// the side's capital: a town of siege.ini by its index, -1 none
do_capital(id,index)
{
	new side = g_MSide[id],key[TR_KEY],name[32]

	if(index >= 0)
	{
		ARP_H9_TownKey(index,key,TR_KEY - 1)
		if(ARP_H9_TownHolder(key) != side)
		{
			ARP_ClientPrint(id,"Your side does not hold that town.")

			return
		}
	}

	if(!tr_rate_save(side,-1,0,key,true))
	{
		ARP_ClientPrint(id,"That cannot be written now. Try again in a moment.")

		return
	}

	tr_town_name(key,name,31)
	tr_side_log(id,side,index >= 0 ? "made it the capital" : "no capital",0,key)

	if(index >= 0)
		ARP_ClientPrint(id,"%s is your capital: the pay tax goes to its treasury.",name)
	else
		ARP_ClientPrint(id,"Your side has no capital now: no pay tax is taken.")

	if(g_MCon[id] >= 0)
		page_main(id)
	else
		page_caps(id)
}

do_rate(id,kind,pct)
{
	new side = g_MSide[id],most = tr_rate_max(kind)

	if(pct < 0 || pct > most)
	{
		ARP_ClientPrint(id,"The %s is 0 to %d per cent.",g_KindWord[kind],most)

		return
	}

	if(!tr_rate_save(side,kind,pct,"",false))
	{
		ARP_ClientPrint(id,"That cannot be written now. Try again in a moment.")

		return
	}

	new what[32]
	formatex(what,31,"%s tax %d%%",g_KindWord[kind],pct)
	tr_side_log(id,side,what,0,"")
	ARP_ClientPrint(id,"The %s of your towns is %d per cent now.",g_KindWord[kind],pct)
	page_rates(id)
}

// a line of the log of every town the side holds (a rate or the capital is the side's, not one town's); the town itself when it is a capital
tr_side_log(id,side,const what[],amount,const town[])
{
	new key[TR_KEY],any

	for(new i,n = ARP_H9_TownCount();i < n;i++)
	{
		ARP_H9_TownKey(i,key,TR_KEY - 1)

		if(ARP_H9_TownHolder(key) == side && (!town[0] || equali(key,town)))
		{
			tr_log(key,id,what,amount)
			any++
		}
	}

	if(!any)
		log_amx("[ARP] treasury: side %d: %d %s",side,id,what)
}

// ---------------------------------------------------------------------------------------------------------------------- the menus of the others

// ARP's /menu: the claimant of a town the Proletarians hold (the Republic's and the Insurrection's officers have the row from ARP_H9Ranks, a faction's from ARP_H9Factions)
public EventMenu(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id >= 1 && id <= MAX_PLAYERS && tr_on() && tr_officer_side(id) == ARP_H9_HOLDER_PRO)
		ARP_AddMenuItem(id,"Town taxes and treasury","MenuRates")

	return PLUGIN_CONTINUE
}

public MenuRates(id)
	H9Treasury_RatesMenu(id)

// the officer's page of the rates and the capital, away from a console
public H9Treasury_RatesMenu(id)
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0

	if(!tr_on())
	{
		ARP_ClientPrint(id,"This map's towns have no treasuries.")

		return 0
	}

	new side = tr_officer_side(id)
	if(!side)
	{
		ARP_ClientPrint(id,"Only the officers of a side or a faction set its taxes.")

		return 0
	}

	g_MCon[id] = -1
	g_MTown[id][0] = 0
	g_MSide[id] = side
	page_rates(id)

	return 1
}

public H9Treasury_Officer(id)
	return tr_on() ? tr_officer_side(id) : 0

// ---------------------------------------------------------------------------------------------------------------------- the taxes of the others

// the per cent of a kind of tax that the holder of a town has set; -1: no say (off, no towns, an unknown town)
public H9Treasury_Rate(const town[],kind)
{
	if(!tr_on() || kind < 0 || kind >= H9TR_KINDS || tr_town_index(town) < 0)
		return -1

	return tr_rate(ARP_H9_TownHolder(town),kind)
}

// the town of a salesman: the town of his property, else the town of the nearest console. 1 or 0
public H9Treasury_TownAt(const Float:origin[3],property,town[],len)
{
	town[0] = 0

	if(!tr_on())
		return 0

	if(property > 0 && ARP_ValidProperty(property) && ARP_H9_TownOfProperty(property,town,len) > 0)
		return 1

	new best = -1,Float:near,Float:d

	for(new c;c < g_Cons;c++)
	{
		d = get_distance_f(origin,g_COrigin[c])

		if(best < 0 || d < near)
		{
			best = c
			near = d
		}
	}

	if(best < 0)
		return 0

	copy(town,len,g_CKey[best])

	return 1
}

// a town's name, for the plugins that do not load ARP_Siege's natives
public H9Treasury_TownName(const town[],out[],len)
{
	if(g_NoSiege)
		return copy(out,len,town)

	tr_town_name(town,out,len)

	return strlen(out)
}

// the sales tax of a salesman's town (0 for none) and the town. None while no treasury can take it (ARP_PropertyTax not running, arp_h9_tax_treasury 0): the buyer would pay
// a tax that left the game
public H9Treasury_SalesTax(const Float:origin[3],property,town[],len)
{
	town[0] = 0

	if(!get_cvar_num("arp_h9_tax_treasury") || !h9_plugin_runs(H9TR_TAXPLUGIN))
		return 0

	if(!H9Treasury_TownAt(origin,property,town,len))
		return 0

	return max(H9Treasury_Rate(town,H9TR_SALES),0)
}

// a tax that was paid goes to the town's treasury: what was added, 0 none (the money has then left the game: the log says so, once a minute at most)
public H9Treasury_Credit(const town[],amount,kind)
{
	if(amount < 1 || kind < 0 || kind >= H9TR_KINDS)
		return 0

	new got = tr_credit(town,amount)

	if(got == amount)
	{
		g_Credited[kind] += amount

		return amount
	}

	g_Lost[kind] += amount

	new now = get_systime()
	if(now - g_LostSaid >= 60)
	{
		g_LostSaid = now
		log_amx("[ARP] treasury: $%d of %s tax for the treasury of %s could not be credited: it left the game (arp_h9_tax_treasury, the database)",amount,g_KindWord[kind],town)
	}

	return 0
}

// the pay tax of a paycheck: the per cent of the side he works for goes to its capital; no capital, no tax. Returns what was withheld, and the capital's name in town
public H9Treasury_PayTax(id,amount,town[],len)
{
	town[0] = 0

	if(!tr_on() || id < 1 || id > MAX_PLAYERS || amount < 1)
		return 0

	new side = tr_pay_side(id),cap[TR_KEY]
	if(side < 1)
		return 0

	tr_capital(side,cap,TR_KEY - 1)
	if(!cap[0])
		return 0

	new tax = h9_tax_of(amount,tr_rate(side,H9TR_PAY))
	if(tax < 1 || H9Treasury_Credit(cap,tax,H9TR_PAY) != tax)
		return 0

	tr_town_name(cap,town,len)

	return tax
}

// whose pay tax a paycheck pays: his player-made faction's, whatever his job; else the side he stands on; 0 none
tr_pay_side(id)
{
	new fac = ARP_H9_FactionOf(id)
	if(fac > 0)
		return ARP_H9_SIDE_BASE + fac

	return max(ARP_H9_SideOf(id),0)
}

// a side's or a faction's pay tax as its people read it (the faction's menu): the per cent, and its capital's name in town[] ("" for none, then no pay tax); -1 while there is no
// treasury
public H9Treasury_SidePay(side,town[],len)
{
	town[0] = 0

	if(!tr_on() || side < 1)
		return -1

	new cap[TR_KEY]
	tr_capital(side,cap,TR_KEY - 1)
	if(cap[0])
		tr_town_name(cap,town,len)

	return tr_rate(side,H9TR_PAY)
}

// ---------------------------------------------------------------------------------------------------------------------- the console command

public CmdDump(id,level,cid)
{
	if(id && !(get_user_flags(id) & ADMIN_RCON))
		return PLUGIN_HANDLED

	console_print(id,"TREASURY on=%d siege=%d towns=%d consoles=%d built=%d model=%d rates=%d",get_pcvar_num(p_On),g_NoSiege ? 0 : 1,g_NoSiege ? 0 : ARP_H9_TownCount(),g_Cons,g_Built,g_PropOk,g_RatesLoaded)
	console_print(id,"credited: sales $%d, stall $%d, pay $%d; lost: sales $%d, stall $%d, pay $%d",g_Credited[0],g_Credited[1],g_Credited[2],g_Lost[0],g_Lost[1],g_Lost[2])

	for(new c;c < g_Cons;c++)
		console_print(id,"  console %s ^"%s^" at %.0f %.0f %.0f, angle %.0f, held by %d, balance %d",g_CKey[c],g_CName[c],g_COrigin[c][0],g_COrigin[c][1],g_COrigin[c][2],g_CAngle[c],g_NoSiege ? 0 : ARP_H9_TownHolder(g_CKey[c]),tr_balance(g_CKey[c]))

	tr_rates_load()
	for(new r;r < g_RNum;r++)
		console_print(id,"  side %d: sales %d, stall %d, pay %d (-1: the default), capital %s",g_RSide[r],g_RRate[r][0],g_RRate[r][1],g_RRate[r][2],g_RCap[r][0] ? g_RCap[r] : "none")

	return PLUGIN_HANDLED
}
