#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <engine>
#include <tsx>
#include <tsfun>
#define ARPVGUI_PAGED
#include <ApolloRP_VGui>
#include <ApolloRP_H9Pay>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Carry>
#include <ApolloRP_H9Treasury>
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)

#define NOTICE_Y 0.2	// H9: how far down the screen the banners of a purchase and of a recruiter stand

#define NPC_TYPES 6
#define GUNSHOP_MODES 3
#define MAX_NPCS 50

new g_Npcs[NPC_TYPES][] = 
{
	"shop",
	"bank",
	"doctor",
	"gunshop",
	"atm",
	"recruiter"
}

new g_NpcHandlers[NPC_TYPES][] =
{
	"EdekaHandle",
	"BankHandle",
	"DoctorHandle",
	"GunshopHandle",
	"AtmHandle",
	"RecruiterHandle"
}

enum SELLING
{
	ITEMID = 0,
	COST,
	// only applies to gunshop
	LICENSE
}

// H9: H9's TSX numbers 0 to 44 (tsconst.inc), the throwing knife 38, H9's reTS PPSh-41 39, laser rifle 40, Mech rocket
// launcher 41, red laser MG42 42, smart pistol 43, smart SMG 44, mining laser 45, flashlight 46 and Strategy's Sapper's Torch 47 and
// construction kit 48 (no shop sells them)
#define MAX_WEAPONS 64
new g_WeaponAmmo[MAX_WEAPONS] =
{
	0,//"kung_fu" (H9: 0 in H9's TSX)
	210,//"glock18",
	// H9: 2 is the Beretta 92F (TSW_BERETTA), on 9mm Parabellum as the akimbo pair
	210,//"beretta",
	210,//"uzi",
	60,//"m3",
	90,//"m4a1",
	210,//"mp5sd",
	210,//"mp5k",
	210,//"aberettas",
	175,//"mk23",
	175,//"amk23",
	60,//"usas",
	70,//"deagle",
	90,//"ak47",
	200,//"57",
	90,//"aug",
	210,//"auzi",
	210,//"tmp",
	30,//"m82a1",
	200,//"mp7",
	60,//"spas",
	175,//"gcolts",
	100,//"glock20",
	175,//"ump",
	0,//"m61grenade",
	0,//"cknife",
	60,//"mossberg",
	90,//"m16a4",
	150,//"mk1",
	0,//"c4",
	200,//"a57",
	50,//"rbull",
	90,//"m60e3",
	60,//"sawed_off",
	0,//"katana",
	0,//"sknife",
	35,//"contender" (H9: 36)
	210,//"askorpion" (H9: 37, the akimbo Skorpions, as the Skorpion here)
	0,//"tknife" (H9: 38)
	213,//"ppsh41" (H9: 39, 7.62 x 25mm: three 71-round drums)
	90,//"laserrifle" (H9: 40, a copy of the M4A1's row)
	0,//"mechrocket" (H9: 41, sold by no shop)
	90,//"mg42" (H9: 42, a copy of the M60E3's row)
	210,//"smartpistol" (H9: 43, as the Glock-18)
	200,//"smartsmg" (H9: 44, as the MP7)
	400,//"mininglaser" (H9: 45, four packs of mining cells)
	0,//"flashlight" (H9: 46, no rounds)
	0,//"sapperstorch" (H9: 47, Strategy's, sold by no shop)
	0,//"buildkit" (H9: 48, Strategy's, sold by no shop)
	0,//"medpack" (H9: 49, Strategy's, sold by no shop)
	0,//"sentrykit" (H9: 50, Strategy's, sold by no shop)
	0,//"satchel" (H9: 51, Strategy's, sold by no shop)
	0,//"entmover" (H9: 52, EntMod's, sold by no shop)
	0,//"teleporter" (H9: 53, Strategy's, sold by no shop)
	0,//"halcyon" (H9: 54, Strategy's, sold by no shop)
	0,0,0,0,0,0,0,0,0// 55 to 63: the other army guns, likewise
}

// the max possible in any given area is 44 assuming
// that the user for some reason makes everything
// restricted or non-restricted
new g_NonRestricted[50][44][SELLING]
new g_Restricted[50][44][SELLING]
new g_Licenses[50][44][SELLING]
new g_WeaponNum[50][3]
new g_RobProfile[50][33]
// H9: the post a recruiting office (type "recruiter") offers, by its npcs.ini line  hirejob "<job>"
new g_HireJob[50][33]
new g_Heal[50] = {-1,...}
// H9: 1 on a doctor whose npcs.ini block has the line  implants "1": the Cloning Officer, whose menu has the Implants entry
new g_Implants[50]
// H9: 1 on a salesman whose npcs.ini block has the line  steady "1": arp_h9_market never moves his prices, and trade with him moves no level
new g_Steady[50]

new g_Selling[50][50][SELLING]
new g_NpcNum
new g_ItemNum[50] = {1,...}
new g_NpcId[50]
//new g_Targetnames[50][33]
//new g_Type[50]
//new Float:g_Time[50]
//new g_Extra[50][50]

new g_MenuPage[MAX_PLAYERS + 1]
new g_Keys = MENU_KEY_0|MENU_KEY_1|MENU_KEY_2|MENU_KEY_3|MENU_KEY_4|MENU_KEY_5|MENU_KEY_6|MENU_KEY_7|MENU_KEY_8|MENU_KEY_9
new g_EdekaMenu[] = "ARP_EdekaMenu"
new g_BankMenu[] = "ARP_BankMenu"
new g_DoctorMenu[] = "ARP_DoctorMenu"
new g_AtmMenu[] = "ARP_AtmMenu"
new g_AtmUse[] = "ARP_AtmUseMenu"
new g_GunshopMenu[] = "ARP_GunshopMenu"
new g_GunshopUseMenu[] = "ARP_GunshopUseMenu"

// for ATM machines/gunshop
new g_Mode[MAX_PLAYERS + 1]
new bool:g_AtBank[MAX_PLAYERS + 1]          // H9: the cash menus were opened at a bank, where no card is needed
new g_NpcType[MAX_NPCS]                      // H9: g_Npcs

// H9: the bank window (the section after CashMove)
new p_BankWindow
new g_MsgBank                                // H9BankWin
new bool:g_BankUp[MAX_PLAYERS + 1]
new g_BankWas[MAX_PLAYERS + 1][5]            // what it shows
new Float:g_BankCmd[MAX_PLAYERS + 1]         // the last command of it

// H9: what came of a purchase (BuyDo) and of a sale (SellDo)
enum
{
	BUY_OK = 0,
	BUY_BROKEN,
	BUY_DEAR,
	BUY_POOR,
	BUY_FULL
}

enum
{
	SELL_OK = 0,
	SELL_FEW,
	SELL_CHEAP,
	SELL_NO
}

// H9: the shop window (the section "the shop window")
#define BUY_MOST 100         // of one row, in one order
new p_ShopWindow
new g_MsgShop                                // H9Shop
new bool:g_ShopUp[MAX_PLAYERS + 1]
new g_ShopMoney[MAX_PLAYERS + 1]             // what it shows: the wallet, the player's things, the prices, the rows that are not goods
new g_ShopHash[MAX_PLAYERS + 1]
new g_ShopVer[MAX_PLAYERS + 1]
new g_ShopRest[MAX_PLAYERS + 1]
new Float:g_ShopCmdAt[MAX_PLAYERS + 1]       // the commands of this second, and the last order
new g_ShopCmds[MAX_PLAYERS + 1]
new bool:g_ShopBusy[MAX_PLAYERS + 1]
new Float:g_ShopOrderAt[MAX_PLAYERS + 1]
new bool:g_Clinic[MAX_PLAYERS + 1]           // the doctor's implants stand in the window's place
new g_MktVer                                 // another number whenever a price has moved

new g_ModeNames[GUNSHOP_MODES][] =
{
	"Permitted",
	"Restricted",
#if GUNSHOP_MODES == 4
	"Licenses",
	"Fill Ammo"
#else
	"Licenses"
#endif
}

new g_CurNpc[MAX_PLAYERS + 1]
new g_CurNpcId[MAX_PLAYERS + 1]
new Float:g_MaxSpeed[MAX_PLAYERS + 1]

new p_FillCost
new p_ProfitFraction
// H9: arp_h9_recruit (the recruiting offices hire and release) and arp_h9_recruit_wait (seconds before one player may join or leave again); when he may next
new p_Recruit
new p_RecruitWait
new Float:g_RecruitAt[MAX_PLAYERS + 1]
// H9: arp_h9_enlist, the minutes between two issues of the recruiting offices' equipment to one character (0: they have none), and arp_h9_enlist_kit, what it is:
// "item;item:count", an item by its name or its key. When each player's character was last given it (get_systime; 0: never)
new p_Enlist
new p_EnlistKit
new g_EnlistAt[MAX_PLAYERS + 1]
new g_EnlistSeq[MAX_PLAYERS + 1]             // an answer of the database for an earlier character of this slot is not for him
new bool:g_EnlistTable

// H9: what the salesmen buy, and their prices (the section before FindNpc)
enum _:MKT
{
	M_NPC = 0,
	M_ITEM,
	M_PAY,          // what npcs.ini has him pay for it; 0: he does not buy it
	Float:M_LEVEL,  // the part of npcs.ini's prices that holds now
	Float:M_GOAL    // where it drifts to
}

#define SELL_MOST 1000
#define SUM_MOST 1000000000     // the largest sum of one order, its tax not counted: twice it still fits in a number
#define ANY_PAY 5            // a salesman who buys anything pays this for an item that no salesman of the map sells or buys

new g_BuyAny[50]             // the percent of its price he pays for any item (npcs.ini:  buy "* percent" ), 0: he buys only what his block lists

// H9: a salesman with  spot "x y z"  lines goes from one of his places to another (the section before FindNpc)
enum _:PLACE
{
	P_NPC = 0,
	Float:P_AT[3]
}

#define MOVE_NEAR 600.0      // nobody is this near to him, or to the place he goes to
#define MOVE_SIGHT 2500.0    // or sees it from this far
#define MOVE_OVERDUE 300     // seconds after which he goes although somebody sees him
#define MOVE_TRADE 160.0     // but never from somebody who stands before him

new Array:g_Places
new g_MoveAt[50]             // when he goes; 0: as soon as nobody sees it
new g_PlaceNow[50]
new p_Move

new Array:g_Mkt
new Array:g_MktKeys
new bool:g_MktUp
new g_MktAt
new p_ShopBuy
new p_Market
new p_MktMin
new p_MktMax
new p_MktEvery
new p_MktTrade
new p_CraftPart
new p_MktFixed
new p_ClonePrice
new p_ImplantPrice            // H9: arp_h9_implant_price, the fee for opening the Cloning Officer's install mode
new g_CloneItem               // H9: Cloning Insurance (ARP_Items, arp_h9_cloning); 0: this map has no such item
new g_PickItem                // H9: the Electronic Lockpick (ARP_H9Lockpick, arp_h9_elockpick); 0: this map has no such item
// the player's open menu: he came by the first menu with Buy and Sell; it is a doctor's; the prices of the list he sees; what he is selling
new bool:g_Front[MAX_PLAYERS + 1]
new g_PayRow[MAX_PLAYERS + 1]                    // what a Black Market dealer asks to pay off his bounties; 0 when the shop shows no such row
new g_MechRow[MAX_PLAYERS + 1]                   // what a Black Market dealer asks for a Mech of no side (ARP_H9Mech); 0 or less when the shop shows no such row
new g_MechSell[MAX_PLAYERS + 1]                  // what he pays for a packed mech of the player's (ARP_H9Mech); 0 or less when the shop shows no such row
new g_FrontDoc[MAX_PLAYERS + 1]
new g_Shown[MAX_PLAYERS + 1][50]
// H9: the sales tax of the salesman a player has open (ARP_H9Treasury, docs\ARP_TREASURY.txt): the per cent of his town's holder, and the town whose treasury takes it. On top of a
// price when the player buys, off the money when he sells; looked up when the salesman's menu opens, so that what he is charged is what he was shown
new g_TaxPct[MAX_PLAYERS + 1]
new g_TaxTown[MAX_PLAYERS + 1][H9TR_TOWN_LEN]
new g_SellRow[MAX_PLAYERS + 1]
new g_SellGear[MAX_PLAYERS + 1]		// the adventure weapon that is offered as that row's item, 0: the item itself
new g_SellNum[MAX_PLAYERS + 1][3]
new g_SellFor[MAX_PLAYERS + 1][3]

enum MODS
{
	HL = 0,
	TS
}

new MODS:g_Mod

public plugin_precache()
{
	arpvgui_precache()
}

// H9: ARP_H9Factions' forward. Ent 0: whether the player has a faction with a bank, 1 or 0; a bank or an ATM: the faction's bank comes up there
new g_FactionBank

FactionBank(id,Ent)
{
	new Ret
	ExecuteForward(g_FactionBank,Ret,id,Ent)
	
	return Ret
}

// H9: ARP_H9Vault's forward. Ent 0: whether there is a storage for the player, 1 or 0; a bank or an ATM: his own opens there
new g_Vault

Vault(id,Ent)
{
	new Ret
	ExecuteForward(g_Vault,Ret,id,Ent)

	return Ret
}

public plugin_init()
{
	g_FactionBank = CreateMultiForward("ARP_H9_FactionBank",ET_STOP2,FP_CELL,FP_CELL)
	g_Vault = CreateMultiForward("ARP_H9_Vault",ET_STOP2,FP_CELL,FP_CELL)
	arpvgui_init("arpnpc")
	
	register_menucmd(register_menuid(g_EdekaMenu),g_Keys,"EdekaMenuHandle")
	register_menucmd(register_menuid(g_BankMenu),g_Keys,"BankMenuHandle")
	register_menucmd(register_menuid(g_DoctorMenu),g_Keys,"DoctorMenuHandle")
	register_menucmd(register_menuid(g_AtmMenu),g_Keys,"AtmMenuHandle")
	register_menucmd(register_menuid(g_AtmUse),g_Keys,"AtmUseMenuHandle")
	register_menucmd(register_menuid(g_GunshopMenu),g_Keys,"GunshopMenuHandle")
	register_menucmd(register_menuid(g_GunshopUseMenu),g_Keys,"GunshopUseMenuHandle")
	
	//register_clcmd("say","CmdSay")
	//ARP_RegisterEvent("Player_Say","CmdSay")
	ARP_AddChat(_,"CmdSay")
	register_clcmd("arp_bank_amount","CmdBankAmount")
	register_clcmd("h9bank","CmdBankWindow")
	p_BankWindow = register_cvar("arp_h9_bank_window","0")
	g_MsgBank = engfunc(EngFunc_RegUserMsg,"H9BankWin",-1)
	register_clcmd("h9shop","CmdShopWindow")
	p_ShopWindow = register_cvar("arp_h9_shop_window","0")
	g_MsgShop = engfunc(EngFunc_RegUserMsg,"H9Shop",-1)
	
	p_FillCost = register_cvar("arp_ammofill_cost","50")
	p_ProfitFraction = register_cvar("arp_profit_fraction","0.25")
	p_Recruit = register_cvar("arp_h9_recruit","0")
	p_RecruitWait = register_cvar("arp_h9_recruit_wait","0")
	p_Enlist = register_cvar("arp_h9_enlist","0")
	p_EnlistKit = register_cvar("arp_h9_enlist_kit","GLOCK-20C;armor_leather#0;10mm Auto Ammo:3;First Aid Kit:3")
	ARP_RegisterEvent("Player_Ready","EventEnlistReady")
	p_ShopBuy = register_cvar("arp_h9_shopbuy","0")
	p_Market = register_cvar("arp_h9_market","0")
	p_MktMin = register_cvar("arp_h9_market_min","70")
	p_MktMax = register_cvar("arp_h9_market_max","140")
	p_MktEvery = register_cvar("arp_h9_market_every","600")
	p_MktTrade = register_cvar("arp_h9_market_trade","1")
	// percent of its worth that a salesman pays for a gun made at a crafting bench (ARP_H9Craft). 100: as for any other
	p_CraftPart = register_cvar("arp_h9_craft_resale","15")
	p_MktFixed = register_cvar("arp_h9_market_fixed","Uniform,Deed,Fuel,Transponder,License,Card,Subscription,Writ,Shielding,Cloaking")
	// what Cloning Insurance costs at every salesman whose npcs.ini block sells it: the number of his sell line is not used, and the market does not move it
	p_ClonePrice = register_cvar("arp_h9_cloning_price","250000")
	// what the Cloning Officer asks for each implant he installs (for a game without his window: for the visit); 0: free
	p_ImplantPrice = register_cvar("arp_h9_implant_price","5000")
	p_Move = register_cvar("arp_h9_npcmove","0")
	// msscript's living salesmen (its salesmen.cpp reads these): 1 and every salesman who wears a player model, but the banks, ATMs, recruiters and terminals, walks
	// as a body of msscript's that keeps to his shop, can be killed, and is back after arp_h9_salesmen_respawn seconds (a third more or less), at times wearing
	// another of arp_h9_salesmen_models when his own is one of them. Who kills one in a town is wanted by its holder with five stars (ARP_H9Wanted)
	register_cvar("arp_h9_salesmen","0")
	register_cvar("arp_h9_salesmen_respawn","450")
	register_cvar("arp_h9_salesmen_models","models/player/proletarian/proletarian.mdl;models/player/proletarian_healthy/proletarian_healthy.mdl;models/player/proletarian_dirty/proletarian_dirty.mdl;models/player/prole_fem/prole_fem.mdl;models/player/prole_bfem/prole_bfem.mdl")
	register_srvcmd("arp_h9_npcmove_show","CmdMoveShow")
	register_srvcmd("arp_h9_npcmove_now","CmdMoveNow")
	set_task(10.0,"MoveTick",_,_,_,"b")
	register_srvcmd("arp_h9_market_show","CmdMktShow")
	register_srvcmd("arp_h9_market_step","CmdMktStep")
	set_task(5.0,"MktTick",_,_,_,"b")
	
	//register_event("CurWeapon","EventCurWeapon","be")
	
	ARP_AddCommand("say /withdraw","Withdraw money if facing a banker")
	ARP_AddCommand("say /deposit","Deposit money if facing a banker")
	
	register_event("DeathMsg","EventDeathMsg","a")
	
	if(module_exists("tsfun") || module_exists("tsx")) g_Mod = TS
	// No such module
	else /*if(module_exists("svencoop")*/ g_Mod = HL
}

public plugin_natives()
{
    set_module_filter("ModuleFilter")
    set_native_filter("NativeFilter")
}

public ModuleFilter(const Module[])
{
    if(equali(Module,"tsfun") || equali(Module,"tsx") || equali(Module,"xstats"))
        return PLUGIN_HANDLED
	
    return PLUGIN_CONTINUE
}

public NativeFilter(const Name[],Index,Trap)
{
    if(!Trap)
        return PLUGIN_HANDLED
        
    return PLUGIN_CONTINUE
}

public ARP_Error(const Reason[])
	pause("d")

public ARP_Init()
{
	ARP_RegisterPlugin("NPCs",ARP_VERSION,"The Apollo RP Team","Adds basic NPCs")
	
	g_Mkt = ArrayCreate(MKT)
	g_Places = ArrayCreate(PLACE)
	arrayset(g_PlaceNow,-1,sizeof g_PlaceNow)

	new FileName[128],ConfigsDir[64],Model[64],Float:Angle,Float:Origin[3],Cache[3][12],Type,Sell[64],Name[33],Temp[64],Zone,Property[64]
	
	new Clone[1]
	g_CloneItem = ARP_FindItemId("Cloning Insurance",Clone,1) > 0 ? Clone[0] : 0
	g_PickItem = ARP_FindItemId("Electronic Lockpick",Clone,1) > 0 ? Clone[0] : 0

	new File = ARP_FileOpen("npcs.ini","r"),Buffer[128]
	if(!File)
		return
	
	while(!feof(File))
	{
		fgets(File,Buffer,127)
		
		new End = strlen(Buffer) - 1
		if(Buffer[0] == ';' || End <= 0)
			continue
		
		if(Buffer[End] == '^n') Buffer[End] = '^0'
		
		// H9: before the others, which take any line that holds their word
		if(mkt_line(Buffer) || move_line(Buffer))
			continue

		if(containi(Buffer,"[END]") != -1)
		{
			if(!file_exists(Model))
			{
				g_HireJob[g_NpcNum][0] = 0
				g_Steady[g_NpcNum] = 0
			}
			else
			{
				precache_model(Model)
				
				g_NpcType[g_NpcNum] = Type
				g_NpcId[g_NpcNum++] = ARP_RegisterNpc(Name,Origin,Angle,Model,g_NpcHandlers[Type],Zone,Property)
				Zone = 0
				
				Property[0] = 0
			}
		}
		else if(containi(Buffer,"name") != -1)
		{
			parse(Buffer,FileName,1,ConfigsDir,63)
			trim(ConfigsDir)
			remove_quotes(ConfigsDir)
			
			copy(Name,32,ConfigsDir)
		}
		else if(containi(Buffer,"type") != -1)
		{
			parse(Buffer,ConfigsDir,1,FileName,63)
			trim(FileName)
			remove_quotes(FileName)
			
			for(new Count;Count < NPC_TYPES;Count++)
				if(equal(g_Npcs[Count],FileName))
					Type = Count
			}
		else if(containi(Buffer,"model") != -1)
		{
			// using configsdir as cache/temp
			parse(Buffer,ConfigsDir,1,Model,63)
			remove_quotes(Model)
		}
		else if(containi(Buffer,"angle") != -1)
		{
			// using file and configsdir as cache/temp
			parse(Buffer,ConfigsDir,1,FileName,63)
			remove_quotes(FileName)
			
			Angle = str_to_float(FileName)
		}
		else if(containi(Buffer,"origin") != -1)
		{
			parse(Buffer,FileName,1,ConfigsDir,63)
			remove_quotes(ConfigsDir)
			
			parse(ConfigsDir,Cache[0],11,Cache[1],11,Cache[2],11)
			
			for(new Count;Count < 3;Count++)
				Origin[Count] = str_to_float(Cache[Count])
		}
		else if(containi(Buffer,"sell") != -1)
		{
			parse(Buffer,FileName,1,Sell,63)
			remove_quotes(Sell)
			
			parse(Sell,FileName,63,ConfigsDir,63,Temp,63)
			
			// Legacy RobMod handler code.
			if(equali(FileName,"0"))
				continue
			else if(is_str_num(FileName))
				g_Selling[g_NpcNum][g_ItemNum[g_NpcNum]][ITEMID] = str_to_num(FileName)
			else
			{
				remove_quotes(FileName)
				
				// H9: gear of the adventure (ApolloRP_H9Gear.inc) is named by its key, "ammo_special#0": the underscore stays and the item is the one of that key
				new Results[1]
				if(contain(FileName,"#") != -1)
				{
					Results[0] = ARP_ItemByKey(FileName)
					if(Results[0] < 1)
					{
						ARP_Log("npcs.ini: a salesman sells %s, which is no gear (arp_h9_gear 1 makes it).",FileName)
						continue
					}
				}
				else
				{
					while(replace(FileName,63,"_"," ") || replace(FileName,63,"^n","")) { }
					
					if((Results[0] = H9_ShopItem(FileName)) < 1)
					{
						ARP_Log("npcs.ini: a salesman sells %s, which is no item.",FileName)
						continue
					}
				}
				g_Selling[g_NpcNum][g_ItemNum[g_NpcNum]][ITEMID] = Results[0]
			}
			
			g_Selling[g_NpcNum][g_ItemNum[g_NpcNum]][COST] = str_to_num(ConfigsDir)
			g_Selling[g_NpcNum][g_ItemNum[g_NpcNum]++][LICENSE] = str_to_num(Temp)
		}	
		else if(containi(Buffer,"heal") != -1)
		{
			parse(Buffer,FileName,1,Sell,63)
			remove_quotes(Sell)
			
			g_Heal[g_NpcNum] = str_to_num(Sell)
		}
		else if(containi(Buffer,"addgun") != -1)
		{
			parse(Buffer,FileName,1,Sell,63)
			remove_quotes(Sell)
			
			parse(Sell,FileName,63,ConfigsDir,63,Temp,63)
			
			remove_quotes(FileName)
			while(replace(FileName,63,"_"," ") || replace(FileName,63,"^n","")) { }
			
			new Results[1],License = clamp(str_to_num(Temp),0,2)
			Results[0] = H9_ShopItem(FileName)
			
			if(!ARP_ValidItemId(Results[0]))
			{
				//ARP_ThrowError(0,"Weapon/License ^"%s^" does not exist.",FileName)
				ARP_Log("Weapon/License %s does not exist.",FileName)
				continue
			}
			
			switch(License)
			{
				case 0 :
				{
					g_NonRestricted[g_NpcNum][g_WeaponNum[g_NpcNum][0]][COST] = str_to_num(ConfigsDir)
					g_NonRestricted[g_NpcNum][g_WeaponNum[g_NpcNum][0]][ITEMID] = Results[0]
					
					g_WeaponNum[g_NpcNum][0]++
				}
				case 1 :
				{
					g_Restricted[g_NpcNum][g_WeaponNum[g_NpcNum][1]][COST] = str_to_num(ConfigsDir)
					g_Restricted[g_NpcNum][g_WeaponNum[g_NpcNum][1]][ITEMID] = Results[0]
					
					g_WeaponNum[g_NpcNum][1]++
				}
				case 2 :
				{
					g_Licenses[g_NpcNum][g_WeaponNum[g_NpcNum][2]][COST] = str_to_num(ConfigsDir)
					g_Licenses[g_NpcNum][g_WeaponNum[g_NpcNum][2]][ITEMID] = Results[0]
					
					g_WeaponNum[g_NpcNum][2]++
				}
			}
		}
		else if(containi(Buffer,"zone") != -1)
			Zone = 1
		else if(containi(Buffer,"property") != -1)
		{
			parse(Buffer,ConfigsDir,1,Property,63)
			remove_quotes(Property)
			trim(Property)
		}
		else if(containi(Buffer,"robprofile") != -1)
		{
			parse(Buffer,ConfigsDir,1,g_RobProfile[g_NpcNum],63)
			remove_quotes(g_RobProfile[g_NpcNum])
			trim(g_RobProfile[g_NpcNum])
		}
		else if(containi(Buffer,"implants") != -1)
		{
			// H9: a doctor who installs implants (msscript implants.cpp); none of the words above is in it
			parse(Buffer,ConfigsDir,1,FileName,63)
			remove_quotes(FileName)
			g_Implants[g_NpcNum] = str_to_num(FileName) ? 1 : 0
		}
		else if(containi(Buffer,"hirejob") != -1)
		{
			// H9: a recruiting office's post; the job's name holds none of the words above (name, type, model ...)
			parse(Buffer,ConfigsDir,1,g_HireJob[g_NpcNum],32)
			remove_quotes(g_HireJob[g_NpcNum])
			trim(g_HireJob[g_NpcNum])
		}
		else if(containi(Buffer,"steady") != -1)
		{
			// H9: a salesman whose prices arp_h9_market never moves (the hive's Mineral Trader); none of the words above is in it
			parse(Buffer,ConfigsDir,1,FileName,63)
			remove_quotes(FileName)
			g_Steady[g_NpcNum] = str_to_num(FileName) ? 1 : 0
		}
	}
	
	fclose(File)
	mkt_sold()
}

// H9: what has happened between a player and the NPC he is with, as the event NPC_Tells (the player, the NPC, one of these), for ARP_H9NpcVoices
enum
{
	TELL_SALE = 1,
	TELL_POOR,
	TELL_BUY,
	TELL_HEAL,
	TELL_JOIN,
	TELL_LEAVE,
	TELL_FULL
}

npc_tells(id,What)
{
	new Data[3]
	Data[0] = id
	Data[1] = g_CurNpcId[id]
	Data[2] = What
	ARP_CallEvent("NPC_Tells",Data,3)
}

// H9: the sales tax of this salesman, for the menus the player opens at him
TaxLook(id,Ent)
{
	new Float:At[3]
	g_TaxPct[id] = 0
	g_TaxTown[id][0] = 0
	if(Ent <= 0 || !pev_valid(Ent))
		return
	entity_get_vector(Ent,EV_VEC_origin,At)
	g_TaxPct[id] = h9_treasury_sales(At,ARP_GetNpcProperty(Ent),g_TaxTown[id],H9TR_TOWN_LEN - 1)
}

// the tax on a price, in whole money (rounded half up)
TaxOn(id,Price)
	return g_TaxTown[id][0] ? h9_tax_of(Price,g_TaxPct[id]) : 0

// a menu's title with the tax: "ARP Shop - 5% tax"
TaxTitle(id,const Base[],Out[],Len)
{
	if(g_TaxPct[id] > 0 && g_TaxTown[id][0])
		format(Out,Len,"%s - %d%% tax",Base,g_TaxPct[id])
	else
		copy(Out,Len,Base)
}

// a row of what he sells: "Pistol - $500 +$25 tax" (the panel draws "$500 +$25 tax" as the row's detail)
TaxBuyRow(id,Out[],Len,const Name[],Price,const Mark[])
{
	new Tax = TaxOn(id,Price)
	if(Tax > 0)
		format(Out,Len,"%s - $%d +$%d tax%s",Name,Price,Tax,Mark)
	else
		format(Out,Len,"%s - $%d%s",Name,Price,Mark)
}

// what he pays for a sale, after the tax: "Iron Ore (3) - $40 ($38 after tax)"
TaxSellText(id,Out[],Len,Pay)
{
	new Tax = TaxOn(id,Pay)
	if(Tax > 0)
		format(Out,Len,"$%d ($%d after tax)",Pay,Pay - Tax)
	else
		format(Out,Len,"$%d",Pay)
}

// the tax of a trade goes to the town's treasury (ARP_PropertyTax through ARP_H9Treasury)
TaxPaid(id,Tax)
{
	if(Tax > 0)
		h9_treasury_credit(g_TaxTown[id],Tax,H9TR_SALES)
}

public EdekaHandle(id,Ent)
{
	TaxLook(id,Ent)
	g_MenuPage[id] = 0
	g_Front[id] = mkt_buys(FindNpc(Ent))
	BankShut(id,true)
	if(ShopOpen(id,Ent))
		return
	g_Front[id] ? ShopFront(id,Ent,0) : Edeka(id,Ent)
}

Edeka(id,Ent)
{
	new Npc = FindNpc(Ent)//,ItemName[33],Menu[512],Len = sizeof Menu - 1,Pos,Num,Keys = (1<<7|1<<8|1<<9)
	
	g_CurNpc[id] = Npc
	g_CurNpcId[id] = Ent
	
	new Title[40]
	TaxTitle(id,"ARP Shop",Title,39)
	new Menu = menu_create(Title,"EdekaMenuHandle"),ItemName[33],ItemNum[10],Command[64],Mark[10]
	if(g_RobProfile[Npc][0] && !g_Front[id])
	{
		menu_additem(Menu,"* Rob","-1")
		menu_addblank(Menu,0)
	}
	for(new Count = 1;Count < g_ItemNum[Npc];Count++)
	{
		ARP_ValidItemId(g_Selling[Npc][Count][ITEMID]) ? ARP_GetItemName(g_Selling[Npc][Count][ITEMID],ItemName,32) : copy(ItemName,32,"BAD ITEM ID: Contact admin")
		g_Shown[id][Count] = mkt_price(Npc,g_Selling[Npc][Count][ITEMID],g_Selling[Npc][Count][COST])
		mkt_mark(Npc,g_Selling[Npc][Count][ITEMID],Mark,9)
		TaxBuyRow(id,Command,63,ItemName,g_Shown[id][Count],Mark)
		num_to_str(g_Selling[Npc][Count][ITEMID],ItemNum,9)
		menu_additem(Menu,Command,ItemNum)
	}
	
	// H9: a Black Market dealer pays off every bounty on him (ARP_H9Wanted, arp_h9_wanted_payoff): the last row
	g_PayRow[id] = RecruitWrit("H9Wanted_PayOffCost",id,Ent,"ARP_H9Wanted.amxx")
	if(g_PayRow[id] > 0)
	{
		format(Command,63,"* Pay off your bounties - $%d",g_PayRow[id])
		menu_additem(Menu,Command,"-2")
	}

	// H9: a Black Market dealer sells a Mech of no side (ARP_H9Mech, arp_h9_mech_dealers): the row after that
	g_MechRow[id] = RecruitWrit("H9Mech_DealerPrice",id,Ent,"ARP_H9Mech.amxx")
	if(g_MechRow[id] > 0)
	{
		format(Command,63,"* Mech - $%d",g_MechRow[id])
		menu_additem(Menu,Command,"-3")
	}
	g_MechSell[id] = RecruitWrit("H9Mech_DealerOffer",id,Ent,"ARP_H9Mech.amxx")
	if(g_MechSell[id] > 0)
	{
		format(Command,63,"* Sell your mech - $%d",g_MechSell[id])
		menu_additem(Menu,Command,"-4")
	}

	arpvgui_menu_display(id,Menu,"arpnpc.shop",Title,"EdekaMenuHandle")
	
	/*
	Pos += format(Menu[Pos],Len - Pos,"ARP Shop^n^n")
	
	new HasProfile = (g_RobProfile[Npc][0] && !g_MenuPage[id]) ? 1 : 0
	for(new Count = g_MenuPage[id] * 7 - 1;Count < g_MenuPage[id] * 7 + 7 - HasProfile;Count++)
	{		
		if(Count >= g_ItemNum[Npc])
			continue
		
		Keys |= (1<<Num)
		
		if(Count == -1 && g_RobProfile[Npc][0])
			Pos += format(Menu[Pos],Len - Pos,"%d. Rob^n",++Num)
		else
		{			
			ARP_ValidItemId(g_Selling[Npc][Count][ITEMID]) ? ARP_GetItemName(g_Selling[Npc][Count][ITEMID],ItemName,32) : copy(ItemName,32,"BAD ITEM ID: Contact admin")
			
			Pos += format(Menu[Pos],Len - Pos,"%d. %s - $%d^n",++Num,ItemName,g_Selling[Npc][Count][COST])
		}
	}
	Pos += format(Menu[Pos],Len - Pos,"^n8. Last Page^n9. Next Page^n^n0. Exit")
	
	show_menu(id,Keys,Menu,-1,g_EdekaMenu)*/
}	

public EdekaMenuHandle(id,Menu,Item)	
{
	menu_destroy(Menu)
	
	if(Item == MENU_EXIT || !ARP_NpcDistance(id,g_CurNpcId[id]))
		return
			
	//new Item = g_MenuPage[id] * 7 + Key,UserCash = ARP_GetUserWallet(id)
	//if(!g_RobProfile[g_CurNpc[id]][0])
	//	Item--
	
	//if(!g_Selling[g_CurNpc[id]][Item][ITEMID] && Item)
	//{
	//	Edeka(id,g_CurNpcId[id])
	//	return
	//}
	
	// the row after the goods: Rob, when there is one, comes before them
	if(g_PayRow[id] > 0 && Item == g_ItemNum[g_CurNpc[id]] - 1 + (g_RobProfile[g_CurNpc[id]][0] && !g_Front[id] ? 1 : 0))
	{
		RecruitWrit("H9Wanted_PayOff",id,g_CurNpcId[id],"ARP_H9Wanted.amxx")
		Edeka(id,g_CurNpcId[id])

		return
	}

	if(g_MechRow[id] > 0 && Item == g_ItemNum[g_CurNpc[id]] - 1 + (g_RobProfile[g_CurNpc[id]][0] && !g_Front[id] ? 1 : 0) + (g_PayRow[id] > 0 ? 1 : 0))
	{
		RecruitWrit("H9Mech_DealerBuy",id,g_CurNpcId[id],"ARP_H9Mech.amxx")

		return
	}

	if(g_MechSell[id] > 0 && Item == g_ItemNum[g_CurNpc[id]] - 1 + (g_RobProfile[g_CurNpc[id]][0] && !g_Front[id] ? 1 : 0) + (g_PayRow[id] > 0 ? 1 : 0) + (g_MechRow[id] > 0 ? 1 : 0))
	{
		RecruitWrit("H9Mech_DealerSell",id,g_CurNpcId[id],"ARP_H9Mech.amxx")

		return
	}

	if(!Item && g_RobProfile[g_CurNpc[id]][0] && !g_Front[id])
	{
		ShopRob(id)

		return
	}

	if(!g_RobProfile[g_CurNpc[id]][0] || g_Front[id]) Item++

	// the Writ of Cassus Belli is not for everybody
	if(RecruitWrit("H9Writ_Refused",id,g_Selling[g_CurNpc[id]][Item][ITEMID]) == 1 || clone_refused(id,g_Selling[g_CurNpc[id]][Item][ITEMID]))
		return

	// H9: a sell line of adventure gear (its key, "ammo_special#0") may end in the number it is sold in: one purchase is that many, for the price of the line
	new What = g_Selling[g_CurNpc[id]][Item][ITEMID],Bundle = ShopBundle(What,g_Selling[g_CurNpc[id]][Item][LICENSE]),ItemName[33]
	new Said = BuyDo(id,What,g_Selling[g_CurNpc[id]][Item][COST],true,Bundle,1,g_Shown[id][Item] + TaxOn(id,g_Shown[id][Item]),true)
	switch(Said)
	{
		case BUY_OK :
		{
			ARP_GetItemName(What,ItemName,32)
			Bought(id,"You have bought %d %s.",Bundle,ItemName)
			npc_tells(id,TELL_SALE)
		}
		case BUY_DEAR :
		{
			client_print(id,print_chat,"[ARP] The price has just changed.")
			Edeka(id,g_CurNpcId[id])
		}
		default :
			BuyRefused(id,Said)
	}
}

public BankHandle(id,Ent)
{
	ShopShut(id,true)
	new Npc = FindNpc(Ent),Menu[512],Len = sizeof Menu - 1
	
	g_CurNpc[id] = Npc
	g_CurNpcId[id] = Ent
	g_AtBank[id] = true
	if(BankOpen(id))
		return
	
	// H9: only a bank with a robprofile can be robbed
	new Row = 3,Pos = copy(Menu,Len,"ARP Bank^n^n1. Withdraw/Deposit^n2. Buy ATM Card ($10)^n3. Buy Debit Card ($100)^n")
	if(g_RobProfile[Npc][0])
		Pos += formatex(Menu[Pos],Len - Pos,"%d. Rob^n",++Row)
	if(FactionBank(id,0))
		Pos += formatex(Menu[Pos],Len - Pos,"%d. The faction's bank^n",++Row)
	if(Vault(id,0))
		Pos += formatex(Menu[Pos],Len - Pos,"%d. Your storage^n",++Row)
	copy(Menu[Pos],Len - Pos,"^n0. Exit")
	arpvgui_show_menu(id,g_Keys,Menu,-1,g_BankMenu,"arpnpc.bank")	
}

public BankMenuHandle(id,Key)
{
	if(!ARP_NpcDistance(id,g_CurNpcId[id]))
		return
	
	// H9: the rows after the last one of the bank
	new Row = g_RobProfile[g_CurNpc[id]][0] ? 4 : 3
	if(Key >= Row)
	{
		if(FactionBank(id,0) && Key == Row++)
			FactionBank(id,g_CurNpcId[id])
		else if(Key == Row)
			Vault(id,g_CurNpcId[id])
		return
	}
	
	switch(Key)
	{
		case 0 :
		{
			g_AtBank[id] = true
			CashMenu(id)
		}
		case 1 :
		{
			new Results[1],Cash = ARP_GetUserWallet(id)
			ARP_FindItemId("ATM Card",Results,1)
			
			if(!Results[0])
			{
				BankSay(id,true,"Internal error: contact admin.")
				return
			}
			
			if(Cash < 10)
			{
				BankSay(id,true,"You don't have enough money.")
				npc_tells(id,TELL_POOR)
				return
			}
			
			// H9: an item that does not fit in the player's inventory (arp_h9_inv_slots) is not sold: no money moves for it
			if(ARP_InvRoom(id,Results[0],1) < 1)
			{
				new Full[32]
				h9_full_text(id,Full,charsmax(Full))
				BankSay(id,true,Full)
				npc_tells(id,TELL_FULL)
				return
			}
	
			ARP_SetUserItemNum(id,Results[0],ARP_GetUserItemNum(id,Results[0]) + 1)
			ARP_SetUserWallet(id,Cash - 10)
			
			new ItemName[33]
			ARP_GetItemName(Results[0],ItemName,32)
			
			BankSay(id,false,"You have purchased 1 %s.",ItemName)
			npc_tells(id,TELL_SALE)
		}
		case 2 :
		{
			new Results[1],Cash = ARP_GetUserWallet(id)
			ARP_FindItemId("Debit Card",Results,1)
			
			if(!Results[0])
			{
				BankSay(id,true,"Internal error: contact admin.")
				return
			}
			
			if(Cash < 100)
			{
				BankSay(id,true,"You don't have enough money.")
				npc_tells(id,TELL_POOR)
				return
			}
			
			// H9: an item that does not fit in the player's inventory (arp_h9_inv_slots) is not sold: no money moves for it
			if(ARP_InvRoom(id,Results[0],1) < 1)
			{
				new Full[32]
				h9_full_text(id,Full,charsmax(Full))
				BankSay(id,true,Full)
				npc_tells(id,TELL_FULL)
				return
			}
	
			ARP_SetUserItemNum(id,Results[0],ARP_GetUserItemNum(id,Results[0]) + 1)
			ARP_SetUserWallet(id,Cash - 100)
			
			new ItemName[33]
			ARP_GetItemName(Results[0],ItemName,32)
			
			BankSay(id,false,"You have purchased 1 %s.",ItemName)
			npc_tells(id,TELL_SALE)
		}
		case 3 :
		{
			if(!g_RobProfile[g_CurNpc[id]][0])
				return
			
			new Data[34]
			Data[0] = id
			copy(Data[1],32,g_RobProfile[g_CurNpc[id]])
			
			ARP_CallEvent("Rob_Begin",Data,34)
			
			return
		}
	}
}

public CmdSay(id,Mode,Args[])
{	
	static Index,Body,Mode = 0
	get_user_aiming(id,Index,Body,100)
	
	if(equali(Args,"/withdraw",9))
		Mode = 1
	else if(equali(Args,"/deposit",8))
		Mode = 2
	else if(equali(Args,"/transfer",9))
		Mode = 3
	else
		return PLUGIN_CONTINUE
	
	new ItemIds[1]
	ARP_FindItemId("Debit Card",ItemIds,1)
	if(Mode == 1 && ARP_ValidItemId(ItemIds[0]) && ARP_GetUserItemNum(id,ItemIds[0]))
	{
		Cash(id,Args,Mode)
		return PLUGIN_HANDLED
	}
	
	new NpcName[33]
	
	if(Index)
	{
		new Classname[33]
		entity_get_string(Index,EV_SZ_classname,Classname,32)
		
		if(equali(Classname,"arp_npc") || equali(Classname,"arp_zone"))
		{			
			if(ARP_GetNpcName(Index,NpcName,32) && containi(NpcName,g_Npcs[1]) != -1)
			{
				Cash(id,Args,Mode)
				return PLUGIN_HANDLED
			}
		}
	}
	
	new EntList[1]
	if(find_sphere_class(id,"arp_zone",100.0,EntList,1))
	{
		Index = EntList[0]
		if(ARP_GetNpcName(Index,NpcName,32) && containi(NpcName,g_Npcs[1]) != -1)
		{
			Cash(id,Args,Mode)
			return PLUGIN_HANDLED
		}
	}
	
	// H9: a bank or a bank terminal he stands at, or an ATM with his card
	if(Mode != 3 && BankNear(id))
	{
		Cash(id,Args,Mode)
		return PLUGIN_HANDLED
	}

	client_print(id,print_chat,"[ARP] You are not at a bank or an ATM.")
	
	//Cash(id,Args,Mode)
	
	return PLUGIN_HANDLED
}

Cash(id,Args[],Mode)
{
	if(Mode == 3)
	{
		new Name[33],StrAmount[33],Amount,Temp[2]
		parse(Args,Temp,1,Name,32,StrAmount,32)
		
		new Target = cmd_target(id,Name,0)
		if(!Target)
		{
			client_print(id,print_chat,"[ARP] Could not find a user matching your input.")
			return PLUGIN_HANDLED
		}
		
		Amount = str_to_num(StrAmount)
		new Bank = ARP_GetUserBank(id)
		if(Amount > Bank)
		{
			client_print(id,print_chat,"[ARP] You do not have enough money in your bank account.")
			return PLUGIN_HANDLED
		}
		
		if(Amount < 1)
		{
			client_print(id,print_chat,"[ARP] Invalid amount; please enter a whole number.")
			return PLUGIN_HANDLED
		}
		
		ARP_SetUserBank(Target,ARP_GetUserBank(Target) + Amount)
		ARP_SetUserBank(id,Bank - Amount)
		
		get_user_name(Target,Name,32)
		client_print(id,print_chat,"[ARP] You have transferred %s $%d.",Name,Amount)
		get_user_name(id,Name,32)
		client_print(Target,print_chat,"[ARP] You have been transferred $%d by %s.",Amount,Name)
		
		return PLUGIN_HANDLED
	}
	
	new AmountStr[64],Temp[2]
	
	remove_quotes(Args)
	parse(Args,Temp,1,AmountStr,63)
	
	new Amount = str_to_num(AmountStr),Cash = Mode == 1 ? ARP_GetUserBank(id) : ARP_GetUserWallet(id)
	if(Amount < 1)
	{
		client_print(id,print_chat,"[ARP] You did not specify a valid amount.")
		return PLUGIN_HANDLED
	}
	else if(Amount > Cash)
	{
		client_print(id,print_chat,"[ARP] You do not have enough money in your %s.",Mode == 1 ? "bank account" : "wallet")
		return PLUGIN_HANDLED
	}
	
	ARP_SetUserWallet(id,Mode == 1 ? ARP_GetUserWallet(id) + Amount : ARP_GetUserWallet(id) - Amount)
	ARP_SetUserBank(id,Mode == 1 ? ARP_GetUserBank(id) - Amount : ARP_GetUserBank(id) + Amount)
	
	client_print(id,print_chat,"[ARP] You have %s $%d %s your bank account.",Mode == 1 ? "withdrawn" : "deposited",Amount,Mode == 1 ? "from" : "into")
	
	return PLUGIN_HANDLED
}

public DoctorHandle(id,Ent)
{
	TaxLook(id,Ent)
	g_MenuPage[id] = 0
	g_Front[id] = mkt_buys(FindNpc(Ent))
	BankShut(id,true)
	if(ShopOpen(id,Ent))
		return
	g_Front[id] ? ShopFront(id,Ent,1) : Doctor(id,Ent)
}

Doctor(id,Ent)
{
	new Npc = FindNpc(Ent)//,ItemName[33],Menu[512],Len = sizeof Menu - 1,Pos,Num
	
	g_CurNpc[id] = Npc
	g_CurNpcId[id] = Ent
	
	new Title[40]
	TaxTitle(id,"ARP Doctor",Title,39)
	new Menu = menu_create(Title,"DoctorMenuHandle"),ItemName[33],ItemNum[10]
	if(g_Heal[Npc] >= 0 && !g_Front[id])
	{
		new Heal[64]
		format(Heal,63,"* Heal Me ($%d)",g_Heal[Npc])
		menu_additem(Menu,Heal,"-1")
		menu_addblank(Menu,0)
	}
	new Command[64],Mark[10]
	for(new Count = 1;Count < g_ItemNum[Npc];Count++)
	{
		ARP_ValidItemId(g_Selling[Npc][Count][ITEMID]) ? ARP_GetItemName(g_Selling[Npc][Count][ITEMID],ItemName,32) : copy(ItemName,32,"BAD ITEM ID: Contact admin")
		num_to_str(g_Selling[Npc][Count][ITEMID],ItemNum,9)
		g_Shown[id][Count] = mkt_price(Npc,g_Selling[Npc][Count][ITEMID],g_Selling[Npc][Count][COST])
		mkt_mark(Npc,g_Selling[Npc][Count][ITEMID],Mark,9)
		TaxBuyRow(id,Command,63,ItemName,g_Shown[id][Count],Mark)
		menu_additem(Menu,Command,ItemNum)
	}

	// H9: the Cloning Officer's install mode (msscript's implants), after the items so that their places in the menu do not move
	if(g_Implants[Npc] && !g_Front[id])
	{
		new Line[64],Price = max(0,get_pcvar_num(p_ImplantPrice))
		if(Price > 0)
			format(Line,63,"Implants - $%d",Price)
		else
			copy(Line,63,"Implants")
		menu_additem(Menu,Line,"-2")
	}

	// H9: the cure of an addiction to Spice (ARP_H9Mining), for an addicted player, last
	if(!g_Front[id])
		CureRow(id,Menu,"-3")
	
	arpvgui_menu_display(id,Menu,"arpnpc.doctor",Title,"DoctorMenuHandle")
}

// H9: a doctor cures an addiction to Spice (ARP_H9Mining's H9Spice_Addiction and H9Spice_Cure, docs\ARP_MINING.txt): the row, for a player who has one
CureRow(id,Menu,const Info[])
{
	if(SpiceCall("H9Spice_Addiction",id,0) <= 0)
		return

	new Line[64],Price = max(0,get_cvar_num("arp_h9_spice_cure_price"))
	if(Price > 0)
		format(Line,63,"Cure addiction - $%d",Price)
	else
		copy(Line,63,"Cure addiction")
	menu_additem(Menu,Line,Info)
}

// ... and the cure, paid from the wallet: ARP_H9Mining says in the chat what came of it
DoctorCure(id)
{
	if(SpiceCall("H9Spice_Cure",id,1) == -1)
		npc_tells(id,TELL_POOR)
}

// a callfunc into ARP_H9Mining with the player and, for H9Spice_Cure, the pay; -2 when it does not run
SpiceCall(const Func[],id,Pay)
{
	if(is_plugin_loaded("ARP_H9Mining.amxx",true) == INVALID_PLUGIN_ID || callfunc_begin(Func,"ARP_H9Mining.amxx") != 1)
		return -2
	callfunc_push_int(id)
	if(equal(Func,"H9Spice_Cure"))
		callfunc_push_int(Pay)
	return callfunc_end()
}

public DoctorMenuHandle(id,Menu,Item)	
{
	// H9: the Implants entry is the one whose info is -2, the cure of an addiction -3
	new Implants,Cure
	if(Item != MENU_EXIT)
	{
		new Access,Info[8],Name[2],Callback
		menu_item_getinfo(Menu,Item,Access,Info,7,Name,1,Callback)
		Implants = equal(Info,"-2")
		Cure = equal(Info,"-3")
	}

	menu_destroy(Menu)
	
	if(Item == MENU_EXIT || !ARP_NpcDistance(id,g_CurNpcId[id]))
		return

	if(Implants)
	{
		ImplantsOpen(id)
		return
	}
	if(Cure)
	{
		DoctorCure(id)
		return
	}
		
	//new Item = g_MenuPage[id] * 7 + Key,Cash = ARP_GetUserWallet(id)
	//if(!g_Selling[g_CurNpc[id]][Item][COST])
	//{
	//	Doctor(id,g_CurNpcId[id])
	//	return
	//}
	
	//if(g_Heal[g_CurNpc[id]] >= 0)
	//	Item--
	
	//if(Item && !g_Selling[g_CurNpc[id]][Item][ITEMID])
	//{
	//	Doctor(id,g_CurNpcId[id])
	//	return
	//}
	
	if(g_Heal[g_CurNpc[id]] >= 0 && !g_Front[id] && !Item)
	{
		DoctorHeal(id)
		return
	}

	if(g_Heal[g_CurNpc[id]] < 0 || g_Front[id]) Item++

	new What = g_Selling[g_CurNpc[id]][Item][ITEMID],ItemName[33]
	if(clone_refused(id,What))
		return

	new Said = BuyDo(id,What,g_Selling[g_CurNpc[id]][Item][COST],true,1,1,g_Shown[id][Item] + TaxOn(id,g_Shown[id][Item]),false)
	switch(Said)
	{
		case BUY_OK :
		{
			ARP_GetItemName(What,ItemName,32)
			Bought(id,"You have bought 1 %s.",ItemName)
			npc_tells(id,TELL_SALE)
		}
		case BUY_DEAR :
		{
			client_print(id,print_chat,"[ARP] The price has just changed.")
			Doctor(id,g_CurNpcId[id])
		}
		default :
			BuyRefused(id,Said)
	}
}

// what a menu says of a purchase that was refused (BuyDo)
BuyRefused(id,Said)
{
	switch(Said)
	{
		case BUY_POOR :
		{
			client_print(id,print_chat,"[ARP] You don't have enough money for that item.")
			npc_tells(id,TELL_POOR)
		}
		case BUY_FULL :
		{
			new Full[32]
			h9_full_text(id,Full,charsmax(Full))
			client_print(id,print_chat,"[ARP] %s",Full)
			npc_tells(id,TELL_FULL)
		}
		default :
			client_print(id,print_chat,"[ARP] This item is broken; please contact the administrator.")
	}
}

// H9: the Cloning Officer opens the install mode of msscript's implants (msscript_implant_open; its answer is in msscript_implant_got) and the player's
// inventory window, where an implant is dragged onto its slot. The fee is for the visit: it is charged when the mode opens and not for each implant, because the
// installs happen in msscript. A mode that is open already (the player has not walked away) costs nothing more. msscript closes it 160 units from where it opened.
ImplantsOpen(id)
{
	if(!cvar_exists("msscript_implant_got"))
	{
		ShopSay(id,false,"The doctor cannot install implants here.")
		return
	}

	if(g_ShopUp[id] && ShopLevel(id) > 1)
	{
		ClinicOpen(id)
		return
	}

	new Price = max(0,get_pcvar_num(p_ImplantPrice)),Cash = ARP_GetUserWallet(id),Answer[96],Said[96]
	if(Cash < Price)
	{
		ShopSay(id,false,"You don't have enough money for that.")
		npc_tells(id,TELL_POOR)
		return
	}

	set_cvar_string("msscript_implant_got","")
	server_cmd("msscript_implant_open %d",id)
	server_exec()
	get_cvar_string("msscript_implant_got",Answer,95)

	if(Answer[0] == '1')
	{
		copy(Said,95,Answer[2])
		ShopSay(id,false,"%s",Said[0] ? Said : "The doctor cannot install implants now.")
		return
	}

	if(Answer[0] == '0' && Price > 0)
	{
		ARP_SetUserWallet(id,Cash - Price)
		Bought(id,"You paid $%d to the doctor.",Price)
	}

	// the inventory window, with the slots the install mode opened. The shop window holds the inventory open and unseen: his game is told again (1), or
	// it would close with the shop
	ShopShut(id,true)
	server_cmd("arp_h9_gear_window %d 1",id)
	server_exec()
	if(!get_cvar_num("arp_h9_gear_got"))
		client_print(id,print_chat,"[ARP] Your inventory cannot be opened now: open it here to install an implant.")
}

// The doctor's implants in the shop window: nothing is paid for looking. msscript says no to a player without one
ClinicOpen(id)
{
	new Answer[128]
	if(ClinicAsk(id,"open","clinic",Answer,127) != '3')
	{
		ShopSay(id,false,"%s",Answer)
		return
	}

	g_Clinic[id] = true
	ClinicTell(id)
	// the window's things have to be there before FITS names their cells: told once more after it
	ClinicAsk(id,"open","clinic",Answer,127)
}

ClinicTell(id)
{
	ShopBegin(id,9)
	write_byte(g_Clinic[id])
	write_long(max(0,get_pcvar_num(p_ImplantPrice)))
	message_end()
}

// The goods again
ClinicShut(id,bool:Tell)
{
	if(!g_Clinic[id])
		return

	new Answer[8]
	g_Clinic[id] = false
	ClinicAsk(id,"clinic","close",Answer,7)
	if(Tell)
		ClinicTell(id)
}

// msscript_implant_<Cmd> <player> <Args>: the first letter of its answer, and in Answer the words after it
ClinicAsk(id,const Cmd[],const Args[],Answer[],Len)
{
	new Got[160]
	copy(Answer,Len,"The doctor cannot do that now.")
	if(!cvar_exists("msscript_implant_got"))
		return 0

	set_cvar_string("msscript_implant_got","")
	server_cmd("msscript_implant_%s %d %s",Cmd,id,Args)
	server_exec()
	get_cvar_string("msscript_implant_got",Got,159)
	if(Got[0] && Got[1] == ' ' && Got[2])
		copy(Answer,Len,Got[2])

	return Got[0]
}

// The doctor installs the implant in a cell. It is paid when it is done and not before: nothing can come between, msscript answers at once
ClinicInstall(id,Cell,Slot,Takes,Seen)
{
	new Price = max(0,get_pcvar_num(p_ImplantPrice)),Args[48],Answer[128]
	if(Price > Seen)
	{
		ShopSay(id,false,"The price has just changed.")
		ClinicTell(id)
		return
	}
	if(ARP_GetUserWallet(id) < Price)
	{
		ShopSay(id,false,"You don't have enough money for that.")
		npc_tells(id,TELL_POOR)
		return
	}

	formatex(Args,47,"install %d %d %d",Cell,Slot,Takes)
	if(ClinicAsk(id,"clinic",Args,Answer,127) != '0')
	{
		ShopSay(id,false,"%s",Answer)
		return
	}

	if(Price > 0)
	{
		ARP_SetUserWallet(id,ARP_GetUserWallet(id) - Price)
		ShopSay(id,true,"%s You paid $%d.",Answer,Price)
	}
	else
		ShopSay(id,true,"%s",Answer)
	npc_tells(id,TELL_SALE)
}

ClinicRemove(id,Slot,Cell)
{
	new Args[32],Answer[128]
	formatex(Args,31,"remove %d %d",Slot,Cell)
	new bool:Done = ClinicAsk(id,"clinic",Args,Answer,127) == '0'
	ShopSay(id,Done,"%s",Answer)
}

DoctorHeal(id)
{
	if(get_user_health(id) >= 100)
	{
		ShopSay(id,false,"You are not injured.")
		return
	}
	
	if(g_MaxSpeed[id])
	{
		ShopSay(id,false,"You are already being healed.")
		return
	}
	
	new Cash = ARP_GetUserWallet(id)
	if(Cash < g_Heal[g_CurNpc[id]])
	{
		ShopSay(id,false,"You do not have enough money to be healed.")
		npc_tells(id,TELL_POOR)
		return
	}
	
	new Data[1]
	Data[0] = id
	if(ARP_CallEvent("Player_HealBegin",Data,1))
		return
	
	g_MaxSpeed[id] = 1.0//entity_get_float(id,EV_FL_maxspeed)
	
	ARP_SetUserSpeed(id,Speed_Override,0.1)
	
	set_task(1.0,"HealUser",id)
	
	ARP_SetUserWallet(id,Cash - g_Heal[g_CurNpc[id]])
	
	ShopSay(id,true,"You are now being healed.")
	npc_tells(id,TELL_HEAL)
	
	set_rendering(id,kRenderFxGlowShell,255,255,255,kRenderNormal,16)
}

public HealUser(id)
{
	if(!is_user_alive(id) || !g_MaxSpeed[id])
		return
	
	if(get_user_health(id) >= 100)
	{
		new Data[1]
		Data[0] = id
		if(ARP_CallEvent("Player_HealEnd",Data,1))
			return
		
		client_print(id,print_chat,"[ARP] You are now completely healed.")
		
		set_rendering(id,kRenderFxNone,255,255,255,kRenderNormal,16)
		
		//entity_set_float(id,EV_FL_maxspeed,g_MaxSpeed[id])
		ARP_SetUserSpeed(id,Speed_None)
		g_MaxSpeed[id] = 0.0
		
		return
	}
	
	entity_set_float(id,EV_FL_health,entity_get_float(id,EV_FL_health) + 1.0)
	
	set_task(1.0,"HealUser",id)
}

public AtmHandle(id,Ent)
{
	ShopShut(id,true)
	new Results[1],Items = ARP_FindItemId("ATM Card",Results,1)
	if(!Items)
	{
		client_print(id,print_chat,"[ARP] Internal error; please contact administrator.")
		return
	}
	
	if(!ARP_GetUserItemNum(id,Results[0]))
	{
		client_print(id,print_chat,"[ARP] You don't have an ATM card.")
		return
	}
	
	g_CurNpc[id] = FindNpc(Ent)
	g_CurNpcId[id] = Ent
	g_AtBank[id] = false
	if(!BankOpen(id))
		CashMenu(id)
}

// H9: withdraw or deposit, at an ATM and at a bank
CashMenu(id)
{
	new Menu[512]
	formatex(Menu,511,"ARP %s^n^nWallet: $%d^nBank account: $%d^n^n1. Withdraw^n2. Deposit^n%s%s^n0. Exit",g_AtBank[id] ? "Bank" : "ATM",ARP_GetUserWallet(id),ARP_GetUserBank(id),
		FactionBank(id,0) ? "3. The faction's bank^n" : "",!Vault(id,0) ? "" : FactionBank(id,0) ? "4. Your storage^n" : "3. Your storage^n")
	arpvgui_show_menu(id,g_Keys,Menu,-1,g_AtmMenu,"arpnpc.atm")
}

// H9: the bank or bank terminal he stands at, or an ATM when he has a card; 0: none
BankNear(id)
{
	new Results[1],Card = ARP_FindItemId("ATM Card",Results,1) ? ARP_GetUserItemNum(id,Results[0]) : 0
	for(new Npc;Npc < g_NpcNum;Npc++)
		if((equal(g_Npcs[g_NpcType[Npc]],"bank") || (Card && equal(g_Npcs[g_NpcType[Npc]],"atm"))) && ARP_NpcDistance(id,g_NpcId[Npc]))
			return g_NpcId[Npc]

	return 0
}

// H9: the amount he typed for the menu
public CmdBankAmount(id)
{
	new Args[16]
	read_args(Args,15)
	remove_quotes(Args)
	trim(Args)

	if(!is_user_alive(id) || !is_valid_ent(g_CurNpcId[id]) || !ARP_NpcDistance(id,g_CurNpcId[id]))
		return PLUGIN_HANDLED

	new Type = g_NpcType[g_CurNpc[id]]
	if((equal(g_Npcs[Type],"bank") || equal(g_Npcs[Type],"atm")) && Args[0])
		CashMove(id,is_str_num(Args) ? str_to_num(Args) : 0)

	return PLUGIN_HANDLED
}

public AtmMenuHandle(id,Key)
{	
	if(!ARP_NpcDistance(id,g_CurNpcId[id]))
		return
	
	if(Key == 2 && FactionBank(id,g_CurNpcId[id]))
		return

	if(Key == (FactionBank(id,0) ? 3 : 2) && Vault(id,g_CurNpcId[id]))
		return
	
	if(Key != 0 && Key != 1)
	{
		if(Key != 9)
			CashMenu(id)
		
		return
	}
	
	g_Mode[id] = Key
	
	new Menu[512],String[] = "Withdraw"
	String = Key ? "Deposit" : "Withdraw"
	
	format(Menu,511,"ARP ATM %s^n^n1. %s $10^n2. %s $20^n3. %s $50^n4. %s $100^n5. %s $250^n6. %s $500^n7. %s $1000^n8. All of it^n9. Another amount^n^n0. Exit",String,String,String,String,String,String,String,String)
	
	arpvgui_show_menu(id,g_Keys,Menu,-1,g_AtmUse,"arpnpc.atmuse")
}

public AtmUseMenuHandle(id,Key)
{
	if(!ARP_NpcDistance(id,g_CurNpcId[id]))
		return
	
	if(Key == 9)
		return

	if(Key == 8)
	{
		client_print(id,print_chat,"[ARP] Type the amount and press Enter.")
		client_cmd(id,"messagemode arp_bank_amount")
		return
	}
	
	new Amount = max(1,g_Mode[id] ? ARP_GetUserWallet(id) : ARP_GetUserBank(id))
	switch(Key)
	{
		case 0 :
		Amount = 10
		case 1 :
		Amount = 20
		case 2 :
		Amount = 50
		case 3 :
		Amount = 100
		case 4 :
		Amount = 250
		case 5 :
		Amount = 500
		case 6 :
		Amount = 1000
	}
	
	CashMove(id,Amount)
}

// H9: between the wallet and the bank account, by g_Mode: 0 out of the bank, 1 into it
CashMove(id,Amount)
{
	if(Amount < 1)
	{
		BankSay(id,true,"That is not an amount.")
		return
	}

	new Cash = g_Mode[id] ? ARP_GetUserWallet(id) : ARP_GetUserBank(id) 
	if(Amount > Cash)
	{
		BankSay(id,true,"You don't have enough money in your %s.",g_Mode[id] ? "wallet" : "bank account")
		npc_tells(id,TELL_POOR)
		return
	}
	
	ARP_SetUserBank(id,g_Mode[id] ? ARP_GetUserBank(id) + Amount : ARP_GetUserBank(id) - Amount)
	ARP_SetUserWallet(id,g_Mode[id] ? ARP_GetUserWallet(id) - Amount : ARP_GetUserWallet(id) + Amount)
	
	BankSay(id,false,"You have %s $%d %s your bank account.",g_Mode[id] ? "deposited" : "withdrawn",Amount,g_Mode[id] ? "into" : "from")
	npc_tells(id,TELL_SALE)
}

// ---- H9: the bank window (arp_h9_bank_window)
//
// A game that draws it (its userinfo key _h9bank is 1; reTS\cl_dll\h9_bank_ui.h) gets a bank or an ATM in the message H9BankWin and answers with the client command "h9bank". Every
// other game has the menus. Both use the same functions for the money and the cards.
// The message, its first byte the op:
//   1 STATE  byte flags (1 an ATM, 2 the credit sign, 4 his faction has a bank, 8 this bank can be robbed, 16 the window comes up, 32 he has a storage), long wallet, long bank account, then for the
//            ATM Card and the Debit Card: byte how many he has, short its price
//   2 NOTE   byte (1: refused), string
//   3 CLOSE
// h9bank in|out <amount or all>, buy <1 the ATM Card, 2 the Debit Card>, store, faction, rob, close

#define BANK_TASK 41900

bool:BankUses(id)
{
	new Key[4]
	if(g_MsgBank < 1 || !get_pcvar_num(p_BankWindow) || is_user_bot(id))
		return false

	h9_uinfo_get(id,"_h9bank",Key,3)

	return str_to_num(Key) > 0
}

BankCards(id,Name[])
{
	new Results[1]

	return ARP_FindItemId(Name,Results,1) ? ARP_GetUserItemNum(id,Results[0]) : 0
}

// Whether he still stands at the bank or the ATM of his window, with his card there
bool:BankHere(id)
{
	if(!is_user_alive(id) || !is_valid_ent(g_CurNpcId[id]) || !ARP_NpcDistance(id,g_CurNpcId[id]))
		return false

	new Type = g_NpcType[g_CurNpc[id]]

	return equal(g_Npcs[Type],"bank") || (equal(g_Npcs[Type],"atm") && BankCards(id,"ATM Card"))
}

// The window comes up with the bank or the ATM of g_CurNpc; false: his game has none
bool:BankOpen(id)
{
	if(!BankUses(id))
		return false

	g_BankUp[id] = true
	BankState(id,16)
	remove_task(id + BANK_TASK)
	set_task(1.0,"BankTick",id + BANK_TASK,_,_,"b")

	return true
}

BankShut(id,bool:Tell)
{
	if(!g_BankUp[id])
		return

	g_BankUp[id] = false
	remove_task(id + BANK_TASK)
	if(!Tell || !is_user_connected(id))
		return

	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgBank,Float:{0.0,0.0,0.0},id)
	write_byte(3)
	message_end()
}

// What the window shows, when it is something else than before
BankState(id,Flags)
{
	new Now[5]
	Now[0] = Flags | (g_AtBank[id] ? 0 : 1) | (arp_credit_sign(id) ? 2 : 0) | (FactionBank(id,0) ? 4 : 0) | (g_AtBank[id] && g_RobProfile[g_CurNpc[id]][0] ? 8 : 0) | (Vault(id,0) ? 32 : 0)
	Now[1] = ARP_GetUserWallet(id)
	Now[2] = ARP_GetUserBank(id)
	Now[3] = min(BankCards(id,"ATM Card"),255)
	Now[4] = min(BankCards(id,"Debit Card"),255)
	new Same
	while(Same < sizeof(Now) && Now[Same] == g_BankWas[id][Same])
		Same++
	if(Same == sizeof(Now))
		return

	g_BankWas[id] = Now
	g_BankWas[id][0] &= ~16

	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgBank,Float:{0.0,0.0,0.0},id)
	write_byte(1)
	write_byte(Now[0])
	write_long(Now[1])
	write_long(Now[2])
	write_byte(Now[3])
	write_short(10)
	write_byte(Now[4])
	write_short(100)
	message_end()
}

// What a bank has to say: in chat, and in the window
BankSay(id,bool:Refused,const Text[],any:...)
{
	static Line[160]
	vformat(Line,159,Text,4)
	client_print(id,print_chat,"[ARP] %s",Line)
	if(!g_BankUp[id])
		return

	if(arp_credit_sign(id))
		arp_credit_convert(Line,160,false)

	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgBank,Float:{0.0,0.0,0.0},id)
	write_byte(2)
	write_byte(Refused)
	write_string(Line)
	message_end()
}

// Once a second while the window is open: he has walked away, or his money has changed by something else
public BankTick(Task)
{
	new id = Task - BANK_TASK
	if(!BankHere(id) || !BankUses(id))
		BankShut(id,true)
	else
		BankState(id,0)
}

public CmdBankWindow(id)
{
	if(!g_BankUp[id])
		return PLUGIN_HANDLED

	new What[12],Arg[16],Float:Now = get_gametime()
	read_argv(1,What,11)
	read_argv(2,Arg,15)
	if(equal(What,"close"))
	{
		BankShut(id,false)
		return PLUGIN_HANDLED
	}

	if(!BankHere(id))
	{
		BankShut(id,true)
		return PLUGIN_HANDLED
	}

	// ten a second at most
	if(Now - g_BankCmd[id] < 0.1 && Now >= g_BankCmd[id])
		return PLUGIN_HANDLED

	g_BankCmd[id] = Now
	if(equal(What,"in") || equal(What,"out"))
	{
		g_Mode[id] = equal(What,"in") ? 1 : 0
		CashMove(id,equal(Arg,"all") ? (g_Mode[id] ? ARP_GetUserWallet(id) : ARP_GetUserBank(id)) : strlen(Arg) < 10 && is_str_num(Arg) ? str_to_num(Arg) : 0)
	}
	else if(equal(What,"buy") && g_AtBank[id] && (equal(Arg,"1") || equal(Arg,"2")))
		BankMenuHandle(id,str_to_num(Arg))
	else if(equal(What,"store") && Vault(id,0))
	{
		BankShut(id,true)
		Vault(id,g_CurNpcId[id])
	}
	else if(equal(What,"faction"))
	{
		BankShut(id,true)
		FactionBank(id,g_CurNpcId[id])
	}
	else if(equal(What,"rob") && g_AtBank[id] && g_RobProfile[g_CurNpc[id]][0])
	{
		BankShut(id,true)
		BankMenuHandle(id,3)
	}

	if(g_BankUp[id])
		BankState(id,0)

	return PLUGIN_HANDLED
}

public GunshopHandle(id,Ent)
{
	TaxLook(id,Ent)
	g_MenuPage[id] = 0
	g_Front[id] = mkt_buys(FindNpc(Ent))
	BankShut(id,true)
	if(ShopOpen(id,Ent))
		return
	Gunshop(id,Ent)
}

Gunshop(id,Ent)
{
	new Npc = FindNpc(Ent),Menu[512],Len = sizeof Menu - 1,Pos,Num,Keys = MENU_KEY_0
	
	g_CurNpc[id] = Npc
	g_CurNpcId[id] = Ent
	
	new Title[40]
	TaxTitle(id,"ARP Gunshop",Title,39)
	Pos += format(Menu[Pos],Len - Pos,"%s^n^n",Title)
	for(new Count;Count < GUNSHOP_MODES;Count++)
	{
		if(g_Mod == TS || !equali(g_ModeNames[Count],"Fill Ammo"))
		{
			Pos += format(Menu[Pos],Len - Pos,"%d. %s^n",++Num,g_ModeNames[Count])
			Keys |= (1<<Count)
		}
	}
	if(g_Front[id])
	{
		new Line[32]
		SellTitle(id,Line,31)
		Pos += format(Menu[Pos],Len - Pos,"%d. %s^n",GUNSHOP_MODES + 1,Line)
		Keys |= (1<<GUNSHOP_MODES)
	}
	Pos += format(Menu[Pos],Len - Pos,"^n0. Exit")

	arpvgui_show_menu(id,Keys,Menu,-1,g_GunshopMenu,"arpnpc.gunshop")
}

public GunshopMenuHandle(id,Key)
{
	g_MenuPage[id] = 0
	// can't think of a better name, sorry
	GunshopMenuHandle2(id,Key)
}

GunshopMenuHandle2(id,Key)
{
	if(!ARP_NpcDistance(id,g_CurNpcId[id]))
		return
	
	if(Key == GUNSHOP_MODES && g_Front[id])
	{
		SellMenu(id)
		return
	}

	if(Key >= GUNSHOP_MODES)
	{
		if(Key != 9)
			Gunshop(id,g_CurNpcId[id])
		
		return
	}
	
	g_Mode[id] = Key
	new ItemName[33],ItemId
	
	switch(Key)
	{
		// non-restricted
		case 0 .. 1 :
		{
			new Results[1]
			ARP_FindItemId(g_ModeNames[Key],Results,1)
			ItemId = Results[0]
		}
		/*// Restricted
		case 1 :
		{
			new Results[2]
			ARP_FindItemId(g_ModeNames[1],Results,2)
			
			for(new Count;Count < 2;Count++)
				if(Results[Count])
			{
				ARP_GetItemName(Results[Count],ItemName,32)
				
				if(containi(g_ModeNames[0],ItemName) == -1)
					ItemId = Results[Count]
			}
		}*/
		case 2 :
			ItemId = -1
		case 3 :
		{
			if(g_Mod != TS) return
			
			new Cost = get_pcvar_num(p_FillCost),Money = ARP_GetUserWallet(id),Tax = TaxOn(id,Cost)
			if(Cost + Tax > Money)
			{
				client_print(id,print_chat,"[ARP] You do not have enough money for this. ($%d)",Cost + Tax)
				return
			}
			
			new Temp,Ammo,Weapon = ts_getuserwpn(id,Temp,Ammo,Temp,Temp)
			if(!g_WeaponAmmo[Weapon])
			{
				client_print(id,print_chat,"[ARP] You must be wielding a weapon that uses ammo.")
				return
			}
			
			if(Ammo >= g_WeaponAmmo[Weapon])
			{
				client_print(id,print_chat,"[ARP] Your ammo for this gun is already topped up.")
				return
			}
			
			ts_setuserammo(id,Weapon,g_WeaponAmmo[Weapon])
			
			ARP_SetUserWallet(id,Money - Cost - Tax)
			TaxPaid(id,Tax)
			
			new Property = ARP_GetNpcProperty(g_CurNpcId[id])
			if(ARP_ValidProperty(Property))
				ARP_PropertySetProfit(Property,floatround(ARP_PropertyGetProfit(Property) + Cost * get_pcvar_float(p_ProfitFraction)))
			
			Bought(id,"Your ammo has been refilled.")
			
			return
		}
	}
	
	//client_print(id,print_chat,"ModeNames: [%s],ItemId: %d,Results: %d,Key: %d,g_Mode: %d",g_ModeNames[Key],ItemId,Results[0],Key,g_Mode[id])
	
	if(!ItemId && ItemId != -1)
	{
		client_print(id,print_chat,"[ARP] Internal error; please contact administrator.")
		return
	}
	
	if(ItemId != -1 && !ARP_GetUserItemNum(id,ItemId))
	{
		client_print(id,print_chat,"[ARP] You do not have a %s license.",g_ModeNames[g_Mode[id]])
		return
	}
	
	//new Menu[512],Pos,Len = sizeof Menu - 1,CountNum
	new Title[40]
	TaxTitle(id,"ARP Gunshop",Title,39)
	new Menu = menu_create(Title,"GunshopUseMenuHandle")
	
	for(new Count,Command[64],Mark[10];Count < g_WeaponNum[g_CurNpc[id]][g_Mode[id]];Count++)
	{
		switch(g_Mode[id])
		{
			case 0 :
				if(ARP_ValidItemId(g_NonRestricted[g_CurNpc[id]][Count][ITEMID]))
				{	
					ARP_GetItemName(g_NonRestricted[g_CurNpc[id]][Count][ITEMID],ItemName,32)
					g_Shown[id][Count] = mkt_price(g_CurNpc[id],g_NonRestricted[g_CurNpc[id]][Count][ITEMID],g_NonRestricted[g_CurNpc[id]][Count][COST])
					mkt_mark(g_CurNpc[id],g_NonRestricted[g_CurNpc[id]][Count][ITEMID],Mark,9)
					TaxBuyRow(id,Command,63,ItemName,g_Shown[id][Count],Mark)
				}
				else
					format(Command,63,"BAD ITEM ID: Contact admin")
			case 1 :
				if(ARP_ValidItemId(g_Restricted[g_CurNpc[id]][Count][ITEMID]))
				{
					ARP_GetItemName(g_Restricted[g_CurNpc[id]][Count][ITEMID],ItemName,32)
					g_Shown[id][Count] = mkt_price(g_CurNpc[id],g_Restricted[g_CurNpc[id]][Count][ITEMID],g_Restricted[g_CurNpc[id]][Count][COST])
					mkt_mark(g_CurNpc[id],g_Restricted[g_CurNpc[id]][Count][ITEMID],Mark,9)
					TaxBuyRow(id,Command,63,ItemName,g_Shown[id][Count],Mark)
				}
				else
					format(Command,63,"BAD ITEM ID: Contact admin")
			case 2 :
				if(ARP_ValidItemId(g_Licenses[g_CurNpc[id]][Count][ITEMID]))
				{
					ARP_GetItemName(g_Licenses[g_CurNpc[id]][Count][ITEMID],ItemName,32)
					TaxBuyRow(id,Command,63,ItemName,g_Licenses[g_CurNpc[id]][Count][COST],"")
				}
				else
					format(Command,63,"BAD ITEM ID: Contact admin")
		}
		
		menu_additem(Menu,Command,"")
	}
	
	g_WeaponNum[g_CurNpc[id]][g_Mode[id]] ? arpvgui_menu_display(id,Menu,"arpnpc.gunbuy",Title,"GunshopUseMenuHandle") : client_print(id,print_chat,"[ARP] There are no items in this category.")
}

// getting a bit long
public GunshopUseMenuHandle(id,Menu,Item)
{	
	menu_destroy(Menu)
	
	if(Item == MENU_EXIT || !ARP_NpcDistance(id,g_CurNpcId[id]))
		return
	
	new Cost,ItemName[33],ItemId
	switch(g_Mode[id])
	{
		case 0 :
		{
			ItemId = g_NonRestricted[g_CurNpc[id]][Item][ITEMID]
			Cost = g_NonRestricted[g_CurNpc[id]][Item][COST]
		}
		case 1 :
		{
			ItemId = g_Restricted[g_CurNpc[id]][Item][ITEMID]
			Cost = g_Restricted[g_CurNpc[id]][Item][COST]
		}
		case 2 :
		{
			ItemId = g_Licenses[g_CurNpc[id]][Item][ITEMID]
			Cost = g_Licenses[g_CurNpc[id]][Item][COST]
		}
	}
	
	new Said = BuyDo(id,ItemId,Cost,g_Mode[id] < 2,1,1,g_Mode[id] < 2 ? g_Shown[id][Item] + TaxOn(id,g_Shown[id][Item]) : -1,true)
	switch(Said)
	{
		case BUY_OK :
		{
			ARP_GetItemName(ItemId,ItemName,32)
			Bought(id,"You have purchased a %s.",ItemName)
			npc_tells(id,TELL_SALE)
		}
		case BUY_DEAR :
		{
			client_print(id,print_chat,"[ARP] The price has just changed.")
			GunshopMenuHandle2(id,g_Mode[id])
		}
		case BUY_POOR :
		{
			client_print(id,print_chat,"[ARP] You do not have enough money for this item.")
			npc_tells(id,TELL_POOR)
			GunshopMenuHandle2(id,g_Mode[id])
		}
		default :
			BuyRefused(id,Said)
	}
}

//public client_PreThink(id)
//	if(g_MaxSpeed[id])
//		entity_set_float(id,EV_FL_maxspeed,0.1)
	
public EventDeathMsg()
{
	new id = read_data(2)
	//entity_set_float(id,EV_FL_maxspeed,g_MaxSpeed[id])
	ARP_SetUserSpeed(id,Speed_None)
	g_MaxSpeed[id] = 0.0
}

// ---- H9: the shop window (arp_h9_shop_window)
//
// A game that draws it (its userinfo key _h9shop is 1; reTS\cl_dll\h9_arpshop.cpp) gets a shop, a doctor or a gunshop as one window for buying and selling, in the message H9Shop, and
// answers with the client command "h9shop". Every other game has the text menus. Both use the same functions for the prices, the goods and the money (BuyDo, SellDo).
// The message, at most 188 bytes, its first byte the op:
//   1 OPEN    byte version (1), byte kind (0 a shop, 1 a doctor, 2 a gunshop), byte flags (1 he buys from players, 2 the credit sign), byte the tax's per cent, long wallet, string his name
//   2 GOODS   byte first row, byte count, byte rows in all, count of { short item, byte flags, long the price of one purchase with its tax, byte how many pieces that is, short its weight
//             in 10 g, string name }. flags: bits 0 and 1 the list (0 none, 1 Permitted, 2 Restricted, 3 Licenses), 4 the price is high, 8 low, 16 the player has not the licence
//   3 OFFERS  byte first, byte count, byte rows in all, count of { short item, short how many the player has, long what he gets for one after the tax, byte flags (4 high, 8 low, 16 worn,
//             32 made at a bench) }
//   4 EXTRAS  byte count, count of { byte id (SHX_), long price (0: none), string label }
//   5 ANSWER  byte (1: it was done), long wallet, string
//   6 CLOSE
//   7 QUOTE   byte (0 buy, 1 sell), short row or item, short how many, long the sum with or after the tax, short the most it can be now
//   8 MONEY   long wallet
//   9 CLINIC  byte (1: the doctor's implants stand in the window's place, 0: the goods again), long what he asks for one; to a game whose _h9shop is 2. Which implants the
//             player has, where they fit and what they take is msscript's MSInv IMPLANTS and FITS
// h9shop quote buy|sell <row or item> <n>, buy <row> <n> <sum he saw>, sell <item> <n> <sum he saw>, extra <id>, close; with the implants install <cell> <slot> <capacity> <fee he saw>,
// remove <slot> <cell>, goods
// An order is a wish: who the salesman is, the place, the goods, the price, the money and the room are looked at here. The sum only keeps the player from paying more, or getting less, than
// he saw.

#define SHOP_TASK 42000
#define SHOP_MSG 188           // the bytes of one message
#define SHOP_OFFERS 128        // the player's things that are listed
#define SHOP_CMDS 10           // commands a second

enum
{
	SHX_ROB = 1,
	SHX_HEAL,
	SHX_CURE,
	SHX_IMPLANTS,
	SHX_PAYOFF,
	SHX_MECH,
	SHX_MECHSELL
}

// the lists of the window, as they are sent
new g_OfNum                                  // SellFill's rows, when it is asked for the window (its Menu is -2)
new g_OfRow[SHOP_OFFERS]
new g_OfGear[SHOP_OFFERS]
new g_OfItem[SHOP_OFFERS]
new g_OfHave[SHOP_OFFERS]
new g_OfPay[SHOP_OFFERS]
new g_OfFlags[SHOP_OFFERS]

bool:ShopUses(id)
	return ShopLevel(id) > 0

// 1: his game draws the window, 2: and the doctor's implants (CLINIC); 0: the text menus
ShopLevel(id)
{
	new Key[4]
	if(g_MsgShop < 1 || !get_pcvar_num(p_ShopWindow) || is_user_bot(id))
		return 0

	// "your things" in the window come from the inventory window (ARP_Inventory's inv_window): without that one there is no shop window either
	if(!get_cvar_num("arp_h9_inv_window") || !arpvgui_wanted(id))
		return 0

	h9_uinfo_get(id,"_h9shop",Key,3)

	return str_to_num(Key)
}

// For the context menu (ARP_H9Ctx): whether the press at this NPC opens the shop window for this player (a shop, a gunshop or a doctor, not a bank or a recruiter)
public H9Shop_Uses(id,Ent)
{
	new Npc = FindNpc(Ent)
	if(Npc < 0 || !is_user_connected(id) || !ShopUses(id))
		return 0

	return ShopKind(Npc) || equal(g_Npcs[g_NpcType[Npc]],"shop") ? 1 : 0
}

// Whether the player still stands at the salesman of his window
bool:ShopHere(id)
	return is_user_alive(id) && is_valid_ent(g_CurNpcId[id]) && ARP_NpcDistance(id,g_CurNpcId[id])

ShopKind(Npc)
	return equal(g_Npcs[g_NpcType[Npc]],"gunshop") ? 2 : equal(g_Npcs[g_NpcType[Npc]],"doctor") ? 1 : 0

// The window comes up with this salesman (TaxLook has been called); false: the player's game has none
bool:ShopOpen(id,Ent)
{
	new Npc = FindNpc(Ent)
	if(Npc < 0 || !ShopUses(id))
		return false

	new Name[33]
	entity_get_string(Ent,EV_SZ_noise1,Name,32)
	g_CurNpc[id] = Npc
	g_CurNpcId[id] = Ent
	ClinicShut(id,false)
	g_ShopUp[id] = true
	g_ShopMoney[id] = ARP_GetUserWallet(id)

	ShopBegin(id,1)
	write_byte(1)
	write_byte(ShopKind(Npc))
	write_byte((g_Front[id] ? 1 : 0) | (arp_credit_sign(id) ? 2 : 0))
	write_byte(g_TaxTown[id][0] ? clamp(g_TaxPct[id],0,100) : 0)
	write_long(g_ShopMoney[id])
	write_string(Name)
	message_end()

	ShopGoods(id)
	ShopOffers(id)
	g_ShopRest[id] = 0
	ShopExtras(id)
	g_ShopHash[id] = ShopThings(id)
	g_ShopVer[id] = g_MktVer
	remove_task(id + SHOP_TASK)
	set_task(1.0,"ShopTick",id + SHOP_TASK,_,_,"b")

	return true
}

ShopShut(id,bool:Tell)
{
	if(!g_ShopUp[id])
		return

	ClinicShut(id,false)
	g_ShopUp[id] = false
	remove_task(id + SHOP_TASK)
	if(!Tell || !is_user_connected(id))
		return

	ShopBegin(id,6)
	message_end()
}

ShopBegin(id,Op)
{
	engfunc(EngFunc_MessageBegin,MSG_ONE,g_MsgShop,Float:{0.0,0.0,0.0},id)
	write_byte(Op)
}

// What a salesman has to say about an order: in chat, and in the window when it is up
ShopSay(id,bool:Done,const Text[],any:...)
{
	static Line[160]
	vformat(Line,159,Text,4)
	client_print(id,print_chat,"[ARP] %s",Line)
	if(!g_ShopUp[id])
		return

	if(arp_credit_sign(id))
		arp_credit_convert(Line,160,false)

	g_ShopMoney[id] = ARP_GetUserWallet(id)
	ShopBegin(id,5)
	write_byte(Done)
	write_long(g_ShopMoney[id])
	write_string(Line)
	message_end()
}

// A row of the goods: what npcs.ini has this salesman sell, in its order; a gunshop's three lists one after the other. False: there is no such row
bool:ShopRow(id,Row,&Item,&Normal,&Bundle,&List)
{
	new Npc = g_CurNpc[id]
	Bundle = 1
	List = 0
	if(Row < 0)
		return false

	if(ShopKind(Npc) != 2)
	{
		if(++Row >= g_ItemNum[Npc])
			return false

		Item = g_Selling[Npc][Row][ITEMID]
		Normal = g_Selling[Npc][Row][COST]
		if(ShopKind(Npc) == 0)
			Bundle = ShopBundle(Item,g_Selling[Npc][Row][LICENSE])

		return true
	}

	while(List < 3 && Row >= g_WeaponNum[Npc][List])
		Row -= g_WeaponNum[Npc][List++]
	switch(List++)
	{
		case 0 :
		{
			Item = g_NonRestricted[Npc][Row][ITEMID]
			Normal = g_NonRestricted[Npc][Row][COST]
		}
		case 1 :
		{
			Item = g_Restricted[Npc][Row][ITEMID]
			Normal = g_Restricted[Npc][Row][COST]
		}
		case 2 :
		{
			Item = g_Licenses[Npc][Row][ITEMID]
			Normal = g_Licenses[Npc][Row][COST]
		}
		default :
			return false
	}

	return true
}

// A sell line of adventure gear (its key, "ammo_special#0") may end in the number it is sold in: one purchase is that many, for the price of the line
ShopBundle(Item,Num)
{
	new Key[2]

	return ARP_GetItemKey(Item,Key,1) ? max(Num,1) : 1
}

// a gunshop's list and the licence for it, which the player has to hold (the licences themselves need none)
bool:ShopLicence(id,List)
{
	new Results[1]
	if(List != 1 && List != 2)
		return true

	return ARP_FindItemId(g_ModeNames[List - 1],Results,1) && Results[0] && ARP_GetUserItemNum(id,Results[0]) > 0
}

ShopRows(Npc)
	return ShopKind(Npc) == 2 ? g_WeaponNum[Npc][0] + g_WeaponNum[Npc][1] + g_WeaponNum[Npc][2] : g_ItemNum[Npc] - 1

ShopGoods(id)
{
	new Npc = g_CurNpc[id],Rows = min(ShopRows(Npc),250),First,Item,Normal,Bundle,List
	do
	{
		// as many rows as one message holds
		new Size = 4,Num,Name[33]
		for(new i = First;i < Rows && ShopRow(id,i,Item,Normal,Bundle,List);i++,Num++)
		{
			ShopName(Item,Name)
			Size += 11 + strlen(Name)
			if(Size > SHOP_MSG)
				break
		}

		ShopBegin(id,2)
		write_byte(First)
		write_byte(Num)
		write_byte(Rows)
		for(new i = First;i < First + Num;i++)
		{
			ShopRow(id,i,Item,Normal,Bundle,List)
			ShopName(Item,Name)
			new Cost = List == 3 ? Normal : mkt_price(Npc,Item,Normal),Float:Level = List == 3 ? 1.0 : mkt_level(Npc,Item)
			write_short(Item)
			write_byte(List | (Level >= 1.1 ? 4 : 0) | (Level <= 0.9 ? 8 : 0) | (ShopLicence(id,List) ? 0 : 16))
			write_long(Cost + TaxOn(id,Cost))
			write_byte(min(Bundle,255))
			write_short(clamp(ShopWeight(Item,Bundle) / 10,0,32767))
			write_string(Name)
		}
		message_end()
		First += Num
		if(!Num)
			break
	}
	while(First < Rows)
}

ShopName(Item,Name[33])
{
	ARP_ValidItemId(Item) ? ARP_GetItemName(Item,Name,32) : copy(Name,32,"BAD ITEM ID: Contact admin")
}

// what so many of an item weigh, in grams (ARP_H9Carry); 0 without it
ShopWeight(Item,Num)
	return max(0,RecruitWrit("H9Carry_Weight",Item,Num,"ARP_H9Carry.amxx"))

// SellFill has a row for the window
ShopOffer(id,Row,Gear,Item,Have,Pay,Float:Level,Flags)
{
	if(g_OfNum >= SHOP_OFFERS)
		return

	g_OfRow[g_OfNum] = Row
	g_OfGear[g_OfNum] = Gear
	g_OfItem[g_OfNum] = Item
	g_OfHave[g_OfNum] = Have
	g_OfPay[g_OfNum] = Pay - TaxOn(id,Pay)
	g_OfFlags[g_OfNum++] = Flags | (Level >= 1.1 ? 4 : 0) | (Level <= 0.9 ? 8 : 0)
}

ShopOffers(id)
{
	new Rest,First
	g_OfNum = 0
	if(g_Front[id])
		SellFill(id,-2,false,Rest)

	do
	{
		new Num = min(g_OfNum - First,(SHOP_MSG - 4) / 9)
		ShopBegin(id,3)
		write_byte(First)
		write_byte(Num)
		write_byte(g_OfNum)
		for(new i = First;i < First + Num;i++)
		{
			write_short(g_OfItem[i])
			write_short(min(g_OfHave[i],32767))
			write_long(g_OfPay[i])
			write_byte(g_OfFlags[i])
		}
		message_end()
		First += Num
	}
	while(First < g_OfNum)
}

// The rows that are not goods, as the text menus have them: Price 0 for none. False: this salesman has no such row for him now
bool:ShopExtra(id,What,&Price,Label[],Len)
{
	new Npc = g_CurNpc[id],Ent = g_CurNpcId[id],Kind = ShopKind(Npc)
	Price = 0
	switch(What)
	{
		case SHX_ROB :
		{
			copy(Label,Len,"Rob")
			return Kind == 0 && g_RobProfile[Npc][0]
		}
		case SHX_HEAL :
		{
			copy(Label,Len,"Heal Me")
			Price = max(0,g_Heal[Npc])
			return Kind == 1 && g_Heal[Npc] >= 0
		}
		case SHX_CURE :
		{
			copy(Label,Len,"Cure addiction")
			Price = max(0,get_cvar_num("arp_h9_spice_cure_price"))
			return Kind == 1 && SpiceCall("H9Spice_Addiction",id,0) > 0
		}
		case SHX_IMPLANTS :
		{
			copy(Label,Len,"Implants")
			Price = max(0,get_pcvar_num(p_ImplantPrice))
			return Kind == 1 && g_Implants[Npc] && !g_Front[id]
		}
		case SHX_PAYOFF :
		{
			copy(Label,Len,"Pay off your bounties")
			return Kind == 0 && (Price = RecruitWrit("H9Wanted_PayOffCost",id,Ent,"ARP_H9Wanted.amxx")) > 0
		}
		case SHX_MECH :
		{
			copy(Label,Len,"Mech")
			return Kind == 0 && (Price = RecruitWrit("H9Mech_DealerPrice",id,Ent,"ARP_H9Mech.amxx")) > 0
		}
		case SHX_MECHSELL :
		{
			copy(Label,Len,"Sell your mech")
			return Kind == 0 && (Price = RecruitWrit("H9Mech_DealerOffer",id,Ent,"ARP_H9Mech.amxx")) > 0
		}
	}

	return false
}

// ... sent when they are others than before
ShopExtras(id)
{
	new Has[SHX_MECHSELL + 1],Price[SHX_MECHSELL + 1],Label[32],Num,Hash = 1
	for(new i = 1;i <= SHX_MECHSELL;i++)
		if(ShopExtra(id,i,Price[i],Label,31))
		{
			Has[i] = 1
			Num++
			Hash = (Hash * 31 + i) * 31 + Price[i]
		}
	if(Hash == g_ShopRest[id])
		return

	g_ShopRest[id] = Hash
	ShopBegin(id,4)
	write_byte(Num)
	for(new i = 1;i <= SHX_MECHSELL;i++)
		if(Has[i])
		{
			new None
			ShopExtra(id,i,None,Label,31)
			write_byte(i)
			write_long(Price[i])
			write_string(Label)
		}
	message_end()
}

// one number for all that the player carries: another one, and the lists are looked at again
ShopThings(id)
{
	new Hash = 1
	for(new Item = 1;ARP_ValidItemId(Item);Item++)
	{
		new Have = ARP_GetUserItemNum(id,Item)
		if(Have > 0)
			Hash = (Hash * 31 + Item) * 31 + Have
	}

	return Hash
}

// Sends what has changed: All after an order and after a refused price
ShopFresh(id,bool:All = false)
{
	new Things = ShopThings(id),Money = ARP_GetUserWallet(id)
	if(All || Things != g_ShopHash[id] || g_ShopVer[id] != g_MktVer)
	{
		g_ShopHash[id] = Things
		g_ShopVer[id] = g_MktVer
		ShopGoods(id)
		ShopOffers(id)
	}
	ShopExtras(id)
	if(Money != g_ShopMoney[id])
	{
		g_ShopMoney[id] = Money
		ShopBegin(id,8)
		write_long(Money)
		message_end()
	}
}

// Once a second while the window is open: he has walked away or died, the prices have moved, or he has other things or other money
public ShopTick(Task)
{
	new id = Task - SHOP_TASK
	if(!ShopHere(id) || !ShopUses(id))
		ShopShut(id,true)
	else
		ShopFresh(id)
}

// What so many cost, without the tax: each one bought raises the price of the next, as when they are bought one by one. Tax: the tax on it, of each one by itself.
// Most: how many of them a wallet pays for. More than SUM_MOST: they cost too much for one order, and nobody can pay it
BuySum(id,Item,Normal,bool:Moves,Num,&Tax,&Most = 0,Wallet = 0)
{
	new Npc = g_CurNpc[id],Total,Cost = Moves ? mkt_price(Npc,Item,Normal) : Normal,Float:Level,Float:Step
	Tax = 0
	Most = 0
	if(Moves && mkt_row(Npc,Item) >= 0 && g_MktUp && get_pcvar_num(p_Market) && !mkt_fixed(Item) && !g_Steady[Npc])
	{
		Level = mkt_level(Npc,Item)
		Step = get_pcvar_float(p_MktTrade) / 100.0
	}
	for(new i;i < Num;i++)
	{
		if(i && Step)
		{
			Level = floatclamp(Level + Step,mkt_min(),mkt_max())
			Cost = Normal > 0 ? max(1,floatround(Normal * Level)) : Normal
		}
		if(Cost > SUM_MOST || Total > SUM_MOST - Cost)
		{
			Tax = 0
			return SUM_MOST + 1
		}

		Total += Cost
		Tax += TaxOn(id,Cost)
		if(Total + Tax <= Wallet)
			Most = i + 1
	}

	return Total
}

// A purchase, by the menus (one) and by the window: Num times Bundle of the item, for no more than Seen with the tax (-1: whatever it costs now). Nothing moves unless it is BUY_OK.
// Moves: the market has a level for it (all but the licences). Profit: a part goes to the property the salesman stands in
BuyDo(id,Item,Normal,bool:Moves,Bundle,Num,Seen,bool:Profit)
{
	new Tax,Cost,Money = ARP_GetUserWallet(id)
	if(Num < 1 || Num > BUY_MOST || !ARP_ValidItemId(Item))
		return BUY_BROKEN

	Cost = BuySum(id,Item,Normal,Moves,Num,Tax)
	if(Seen >= 0 && Cost + Tax > Seen)
		return BUY_DEAR

	if(Cost > SUM_MOST || Money < Cost + Tax)
		return BUY_POOR

	// H9: an item that does not fit in the player's inventory (arp_h9_inv_slots) is not sold: no money moves for it
	if(ARP_InvRoom(id,Item,Bundle * Num) < Bundle * Num)
		return BUY_FULL

	ARP_SetUserItemNum(id,Item,ARP_GetUserItemNum(id,Item) + Bundle * Num)
	ARP_SetUserWallet(id,Money - Cost - Tax)
	TaxPaid(id,Tax)
	if(Moves)
		mkt_traded(g_CurNpc[id],Item,Num)

	new Property = Profit ? ARP_GetNpcProperty(g_CurNpcId[id]) : 0
	if(Profit && ARP_ValidProperty(Property))
		ARP_PropertySetProfit(Property,floatround(ARP_PropertyGetProfit(Property) + Cost * get_pcvar_float(p_ProfitFraction)))

	return BUY_OK
}

// A sale's sum, or the wallet after it, would not fit in a number: nothing is sold then
bool:SellOver(id,Row,Item,Num,Float:Worth)
{
	new One = SellPay(Row,Item,1,Worth)

	return One < 0 || float(One) * Num > float(SUM_MOST) || float(ARP_GetUserWallet(id)) + float(One) * Num > 2.0 * SUM_MOST
}

// A sale of what g_SellRow and g_SellGear say, by the menus and by the window: for no less than Seen, before the tax. Nothing moves unless it is SELL_OK. Total: what he pays, Tax: what
// the town takes of it
SellDo(id,Num,Seen,&Total,&Tax,Name[33])
{
	new Row = g_SellRow[id],Npc = g_CurNpc[id],Float:Worth,Item = SellItem(id,Row,Worth),As = ArrayGetCell(g_Mkt,Row,M_ITEM),Have = Item ? ARP_GetUserItemNum(id,Item) : 0
	if(Item)
		ARP_GetItemName(Item,Name,32)
	if(Num < 1 || Num > SELL_MOST || Have < Num)
		return SELL_FEW

	if(SellOver(id,Row,Item,Num,Worth))
		return SELL_NO

	Total = SellPay(Row,Item,Num,Worth)
	if(Total < Seen)
		return SELL_CHEAP

	ARP_SetUserItemNum(id,Item,Have - Num)
	if(ARP_GetUserItemNum(id,Item) != Have - Num)
		return SELL_NO

	// H9: the sales tax comes off what he is paid, and goes to the town
	Tax = TaxOn(id,Total)
	ARP_SetUserWallet(id,ARP_GetUserWallet(id) + Total - Tax)
	TaxPaid(id,Tax)
	mkt_traded(Npc,As,-Num)

	return SELL_OK
}

SellSaid(id,Num,const Name[],Total,Tax)
{
	if(Tax > 0)
		ShopSay(id,true,"You have sold %d %s for $%d: $%d after $%d tax.",Num,Name,Total,Total - Tax,Tax)
	else
		ShopSay(id,true,"You have sold %d %s for $%d.",Num,Name,Total)
	npc_tells(id,TELL_BUY)
}

// The player's thing the window names: g_SellRow and g_SellGear are set as the sell menu sets them. False: it is not bought here
bool:ShopPick(id,Item)
{
	new Rest
	g_OfNum = 0
	if(!g_Front[id] || Item < 1)
		return false

	SellFill(id,-2,false,Rest)
	for(new i;i < g_OfNum;i++)
		if(g_OfItem[i] == Item)
		{
			g_SellRow[id] = g_OfRow[i]
			g_SellGear[id] = g_OfGear[i]
			return true
		}

	return false
}

ShopQuote(id,bool:Sell,What,Num)
{
	new Sum,Most
	if(Sell)
	{
		if(!ShopPick(id,What))
		{
			ShopSay(id,false,"That is not bought here.")
			return
		}
		new Float:Worth,Item = SellItem(id,g_SellRow[id],Worth)
		Most = Item ? min(ARP_GetUserItemNum(id,Item),SELL_MOST) : 0
		Num = clamp(Num,1,SELL_MOST)
		if(Item && SellOver(id,g_SellRow[id],Item,Num,Worth))
			Most = 0
		else if(Item)
			Sum = SellPay(g_SellRow[id],Item,Num,Worth)
		Sum -= TaxOn(id,Sum)
	}
	else
	{
		new Item,Normal,Bundle,List,Tax,Cost
		if(!ShopRow(id,What,Item,Normal,Bundle,List) || !ARP_ValidItemId(Item))
			return

		Num = clamp(Num,1,BUY_MOST)
		Cost = BuySum(id,Item,Normal,List != 3,Num,Tax)
		Sum = Cost + Tax
		if(ShopLicence(id,List))
		{
			BuySum(id,Item,Normal,List != 3,BUY_MOST,Tax,Most,ARP_GetUserWallet(id))
			if(Most)
				Most = min(Most,ARP_InvRoom(id,Item,Most * Bundle) / Bundle)
			// one policy covers one life, and nobody holds two
			if(Item == g_CloneItem)
				Most = min(Most,ARP_GetUserItemNum(id,Item) > 0 ? 0 : 1)
		}
	}

	ShopBegin(id,7)
	write_byte(Sell)
	write_short(What)
	write_short(Num)
	write_long(Sum)
	write_short(Most)
	message_end()
}

// Every answer to an order is followed by the goods and the player's things, also when he was refused
ShopBuy(id,Row,Num,Seen)
{
	ShopBuyTry(id,Row,Num,Seen)
	ShopFresh(id,true)
}

ShopBuyTry(id,Row,Num,Seen)
{
	new Item,Normal,Bundle,List,Name[33]
	if(!ShopRow(id,Row,Item,Normal,Bundle,List) || Num < 1 || Num > BUY_MOST)
	{
		ShopSay(id,false,"That is not sold here.")
		return
	}
	if(!ShopLicence(id,List))
	{
		ShopSay(id,false,"You do not have a %s license.",g_ModeNames[List - 1])
		return
	}

	// the Writ of Cassus Belli is not for everybody (ARP_Siege tells him), and Cloning Insurance is one at a time
	if(ShopKind(g_CurNpc[id]) == 0 && RecruitWrit("H9Writ_Refused",id,Item) == 1)
	{
		ShopSay(id,false,"That is not sold to you.")
		return
	}
	if(clone_refused(id,Item))
		return
	if(Item && Item == g_CloneItem && Num > 1)
	{
		ShopSay(id,false,"One policy is all you can hold.")
		return
	}

	ShopName(Item,Name)
	switch(BuyDo(id,Item,Normal,List != 3,Bundle,Num,Seen,ShopKind(g_CurNpc[id]) != 1))
	{
		case BUY_OK :
		{
			ShopSay(id,true,"You have bought %d %s.",Bundle * Num,Name)
			npc_tells(id,TELL_SALE)
		}
		case BUY_BROKEN :
			ShopSay(id,false,"This item is broken; please contact the administrator.")
		case BUY_DEAR :
			ShopSay(id,false,"The price has just changed.")
		case BUY_POOR :
		{
			ShopSay(id,false,"You don't have enough money for that item.")
			npc_tells(id,TELL_POOR)
		}
		case BUY_FULL :
		{
			h9_full_text(id,Name,charsmax(Name))
			ShopSay(id,false,"%s",Name)
			npc_tells(id,TELL_FULL)
		}
	}
}

ShopSell(id,Item,Num,Seen)
{
	if(Num < 1 || Num > SELL_MOST || !ShopPick(id,Item))
	{
		ShopSay(id,false,"That is not bought here.")
		ShopFresh(id,true)
		return
	}

	// the sum the player saw is after the tax
	new Total,Tax,Name[33],Float:Worth,Said = SELL_FEW
	if(SellItem(id,g_SellRow[id],Worth) == Item && ARP_GetUserItemNum(id,Item) >= Num)
	{
		Total = SellPay(g_SellRow[id],Item,Num,Worth)
		Said = SellOver(id,g_SellRow[id],Item,Num,Worth) ? SELL_NO : Total - TaxOn(id,Total) < Seen ? SELL_CHEAP : SellDo(id,Num,Total,Total,Tax,Name)
	}
	switch(Said)
	{
		case SELL_OK :
			SellSaid(id,Num,Name,Total,Tax)
		case SELL_FEW :
			ShopSay(id,false,"You do not have that many any more.")
		case SELL_CHEAP :
			ShopSay(id,false,"The price has just changed.")
		case SELL_NO :
			ShopSay(id,false,"This cannot be sold right now.")
	}
	ShopFresh(id,true)
}

ShopDoExtra(id,What)
{
	new Price,Label[32]
	if(!ShopExtra(id,What,Price,Label,31))
	{
		ShopSay(id,false,"That is not to be had here now.")
		ShopFresh(id)
		return
	}

	switch(What)
	{
		case SHX_ROB :
		{
			ShopShut(id,true)
			ShopRob(id)
			return
		}
		case SHX_HEAL :
			DoctorHeal(id)
		case SHX_CURE :
			DoctorCure(id)
		case SHX_IMPLANTS :
		{
			// the inventory window comes in its place; when he is refused, the shop stays
			ImplantsOpen(id)
			if(!g_ShopUp[id])
				return
		}
		case SHX_PAYOFF :
			RecruitWrit("H9Wanted_PayOff",id,g_CurNpcId[id],"ARP_H9Wanted.amxx")
		case SHX_MECH :
			RecruitWrit("H9Mech_DealerBuy",id,g_CurNpcId[id],"ARP_H9Mech.amxx")
		case SHX_MECHSELL :
			RecruitWrit("H9Mech_DealerSell",id,g_CurNpcId[id],"ARP_H9Mech.amxx")
	}
	ShopFresh(id)
}

public CmdShopWindow(id)
{
	if(!g_ShopUp[id])
		return PLUGIN_HANDLED

	new What[8],Arg[4][12],Num[4],Float:Now = get_gametime()
	read_argv(1,What,7)
	if(equal(What,"close"))
	{
		ShopShut(id,false)
		return PLUGIN_HANDLED
	}

	if(!ShopHere(id))
	{
		ShopShut(id,true)
		return PLUGIN_HANDLED
	}

	if(Now - g_ShopCmdAt[id] >= 1.0 || Now < g_ShopCmdAt[id])
	{
		g_ShopCmdAt[id] = Now
		g_ShopCmds[id] = 0
	}
	new bool:Order = bool:(equal(What,"buy") || equal(What,"sell")),bool:Soon
	if(Order || equal(What,"install") || equal(What,"remove"))
	{
		// two orders at once are one press that was sent twice
		Soon = Now - g_ShopOrderAt[id] < 0.2 && Now >= g_ShopOrderAt[id]
		if(!Soon)
			g_ShopOrderAt[id] = Now
	}
	if(++g_ShopCmds[id] > SHOP_CMDS || Soon)
	{
		// an order is answered, a question is not; and only once until one is taken again
		if(!equal(What,"quote") && g_ShopCmds[id] < SHOP_CMDS + 10 && !g_ShopBusy[id])
		{
			g_ShopBusy[id] = true
			ShopSay(id,false,"Not so fast.")
		}
		return PLUGIN_HANDLED
	}
	g_ShopBusy[id] = false

	// whole numbers of at most nine digits; anything else is none
	for(new i;i < 4;i++)
	{
		read_argv(i + 2,Arg[i],11)
		Num[i] = Arg[i][0] && strlen(Arg[i]) < 10 && is_str_num(Arg[i]) ? str_to_num(Arg[i]) : -1
	}

	if(equal(What,"quote") && (equal(Arg[0],"buy") || equal(Arg[0],"sell")))
	{
		if(Num[1] >= 0 && Num[2] > 0)
			ShopQuote(id,equal(Arg[0],"sell") ? true : false,Num[1],Num[2])
	}
	else if(Order && Num[0] >= 0 && Num[1] > 0 && Num[2] >= 0)
		equal(What,"buy") ? ShopBuy(id,Num[0],Num[1],Num[2]) : ShopSell(id,Num[0],Num[1],Num[2])
	else if(equal(What,"goods"))
		ClinicShut(id,true)
	else if(g_Clinic[id] && equal(What,"install") && Num[0] >= 0 && Num[1] >= 0 && Num[2] >= 0 && Num[3] >= 0)
	{
		ClinicInstall(id,Num[0],Num[1],Num[2],Num[3])
		ShopFresh(id)
	}
	else if(g_Clinic[id] && equal(What,"remove") && Num[0] >= 0 && Num[1] >= 0)
	{
		ClinicRemove(id,Num[0],Num[1])
		ShopFresh(id)
	}
	else if(equal(What,"extra") && Num[0] > 0)
		ShopDoExtra(id,Num[0])
	else
		ShopSay(id,false,"That is not a command.")

	return PLUGIN_HANDLED
}

// ---- H9: the recruiting offices (NPC type "recruiter") -------------------------------------------------------------------------------------------

// The team the access letters of a job put a player on: ARP_Core's rule (H9_TeamOfAccess, include\ApolloRP_H9Teams.inc): the police letter, the medical letter or g make him the
// Middle Sea Republic's (1), a letter of arp_h9_insurgent_access the Insurrection's (2), anything else the Proletarians' (3). A copy of one short rule, so that this plugin needs no
// native of the core for it; a change of that rule is a change here.
RecruitTeamOf(Access)
{
	new Letters[JOB_ACCESSES + 1],Msr
	get_cvar_string(g_PoliceAccessCvar,Letters,JOB_ACCESSES)
	Msr = ARP_AccessToInt(Letters)
	get_cvar_string(g_MedicalAccessCvar,Letters,JOB_ACCESSES)
	Msr |= ARP_AccessToInt(Letters)
	copy(Letters,JOB_ACCESSES,"g")
	Msr |= ARP_AccessToInt(Letters)
	if(Access & Msr)
		return 1

	get_cvar_string("arp_h9_insurgent_access",Letters,JOB_ACCESSES)
	if(Access & ARP_AccessToInt(Letters))
		return 2

	return 3
}

RecruitFactionName(Team,Name[],Len)
{
	if(Team == 1)
		copy(Name,Len,"the Middle Sea Republic")
	else if(Team == 2)
		copy(Name,Len,"the Insurrection")
	else
		copy(Name,Len,"the Proletarians")
}

// ARP_ForceModel (callfunc): the factions that have an office on this map, a bit for each team; -1 while the jobs are not loaded
public H9_Offices()
{
	if(!get_pcvar_num(p_Recruit))
		return 0

	new Results[1],Offices
	for(new Npc;Npc < g_NpcNum;Npc++)
	{
		if(!g_HireJob[Npc][0])
			continue
		if(!ARP_FindJobId(g_HireJob[Npc],Results,1))
			return -1
		Offices |= 1<<RecruitTeamOf(ARP_GetJobAccess(Results[0]))
	}

	return Offices
}

// ARP_H9Guards (callfunc): the side the recruiting office Ent serves now: its town's holder where ARP_SiegeDoors hands the office over (arp_h9_holder_recruit), else the faction of its
// hirejob (1 the Republic, 2 the Insurrection, 3 the Proletarians, as RecruitTeamOf). 0 when Ent is no office or the jobs are not loaded
public H9_OfficeSide(Ent)
{
	new Npc = FindNpc(Ent),Results[1]
	if(Npc == FAILED || !g_HireJob[Npc][0])
		return 0

	if(is_plugin_loaded("ARP_SiegeDoors.amxx",true) >= 0 && callfunc_begin("SD_OfficeHolder","ARP_SiegeDoors.amxx") == 1)
	{
		callfunc_push_int(Ent)
		new Holder = callfunc_end()
		if(Holder > 0)
			return Holder
	}

	if(!ARP_FindJobId(g_HireJob[Npc],Results,1))
		return 0

	return RecruitTeamOf(ARP_GetJobAccess(Results[0]))
}

// what this faction has on the player's head (ARP_H9Wanted), 0: he is not wanted by it
RecruitBounty(id,Team)
{
	new Plugin = is_plugin_loaded("ARP_H9Wanted.amxx",true),Temp[2],Status[16],Text[256]
	if(Plugin < 0)
		return 0
	get_plugin(Plugin,Temp,1,Temp,1,Temp,1,Temp,1,Status,15)
	if((!equal(Status,"running") && !equal(Status,"debug")) || callfunc_begin("H9Wanted_List","ARP_H9Wanted.amxx") != 1)
		return 0
	callfunc_push_int(id)
	callfunc_push_array(Text,sizeof Text,true)
	callfunc_push_int(255)
	callfunc_end()

	// "side|faction|bounty|on sight", a line for each
	for(new At,Next;Text[At];At = Next)
	{
		new Line[96],Part[3][40]
		Next = At + copyc(Line,95,Text[At],'^n')
		if(Text[Next])
			Next++
		for(new i,From;i < 3;i++)
		{
			From += copyc(Part[i],39,Line[From],'|')
			if(Line[From])
				From++
		}
		if(str_to_num(Part[0]) == Team)
			return str_to_num(Part[2])
	}

	return 0
}

// the faction's uniform, for a member who has none (ARP_Uniforms gives it and says so)
RecruitUniform(id,Team)
{
	if(is_plugin_loaded("ARP_Uniforms.amxx",true) == INVALID_PLUGIN_ID || callfunc_begin("H9_UniformIssue","ARP_Uniforms.amxx") != 1)
	{
		client_print(id,print_chat,"[ARP] This office has no uniforms.")
		return
	}
	callfunc_push_int(id)
	callfunc_push_int(Team)
	callfunc_end()
}

// the Writ of Cassus Belli (ARP_Siege) and combat shielding (ARP_H9Shielding): the answer of one of their functions, -1 when that plugin does not run
RecruitWrit(const Func[],id = 0,Value = 0,const File[] = "ARP_Siege.amxx")
{
	new Plugin = is_plugin_loaded(File,true),Temp[2],Status[16]
	if(Plugin < 0)
		return -1
	get_plugin(Plugin,Temp,1,Temp,1,Temp,1,Temp,1,Status,15)
	if((!equal(Status,"running") && !equal(Status,"debug")) || callfunc_begin(Func,File) != 1)
		return -1
	if(id)
	{
		callfunc_push_int(id)
		callfunc_push_int(Value)
	}

	return callfunc_end()
}

// the ranks that reputation opens (ARP_H9Ranks): the answer of one of its functions, 0 when that plugin does not run
RecruitRank(const Func[],id,Team)
{
	new Plugin = is_plugin_loaded("ARP_H9Ranks.amxx",true),Temp[2],Status[16]
	if(Plugin < 0)
		return 0
	get_plugin(Plugin,Temp,1,Temp,1,Temp,1,Temp,1,Status,15)
	if((!equal(Status,"running") && !equal(Status,"debug")) || callfunc_begin(Func,"ARP_H9Ranks.amxx") != 1)
		return 0
	callfunc_push_int(id)
	callfunc_push_int(Team)

	return callfunc_end()
}

// whether the faction takes him in (ARP_H9Ranks: H9Rank_Join); when not, Why has the reason. Without that plugin it does
bool:RecruitTakes(id,Team,Why[128])
{
	new Plugin = is_plugin_loaded("ARP_H9Ranks.amxx",true),Temp[2],Status[16]
	Why[0] = 0
	if(Plugin < 0)
		return true
	get_plugin(Plugin,Temp,1,Temp,1,Temp,1,Temp,1,Status,15)
	if((!equal(Status,"running") && !equal(Status,"debug")) || callfunc_begin("H9Rank_Join","ARP_H9Ranks.amxx") != 1)
		return true
	callfunc_push_int(id)
	callfunc_push_int(Team)
	callfunc_push_array(Why,sizeof Why,true)
	callfunc_push_int(charsmax(Why))

	return callfunc_end() != 0
}

// the job this office offers (Results[0]): npcs.ini's hirejob, or under a town's holder the holder's (ARP_SiegeDoors, arp_h9_holder_recruit). false: none, and he is told why
bool:RecruitJob(id,Npc,Ent,Results[1])
{
	new Job[33],Why[128],Plugin = is_plugin_loaded("ARP_SiegeDoors.amxx",true),Temp[2],Status[16],Got
	copy(Job,32,g_HireJob[Npc])

	if(Plugin >= 0)
	{
		get_plugin(Plugin,Temp,1,Temp,1,Temp,1,Temp,1,Status,15)
		if((equal(Status,"running") || equal(Status,"debug")) && callfunc_begin("SD_RecruitJob","ARP_SiegeDoors.amxx") == 1)
		{
			new Theirs[33]
			callfunc_push_int(Ent)
			callfunc_push_array(Theirs,sizeof Theirs,true)
			callfunc_push_int(charsmax(Theirs))
			callfunc_push_array(Why,sizeof Why,true)
			callfunc_push_int(charsmax(Why))
			Got = callfunc_end()
			if(Got == 1)
				copy(Job,32,Theirs)
		}
	}

	if(Got == 2)
	{
		client_print(id,print_chat,"[ARP] %s",Why)
		return false
	}

	if(!Job[0] || !ARP_FindJobId(Job,Results,1))
	{
		client_print(id,print_chat,"[ARP] This office has no post to offer.")
		return false
	}

	return true
}

// H9: something was bought: the line in his log (the console only, for a game that draws the banner), and a banner on his screen. It stands high, clear of the plaque of the one he is buying from
Bought(id,const Fmt[],any:...)
{
	new Text[160]
	vformat(Text,159,Fmt,3)
	client_print(id,h9vgui_supported(id) && h9_look_on(id) ? print_console : print_chat,"[ARP] %s",Text)
	h9vgui_notice(id,"arp.bought",H9V_NOTICE_BANNER,Text,3.0,0.5,150,235,160,-1.0,NOTICE_Y)
}

// H9: what a recruiter says to a player: a banner on his screen (h9vgui_notice) and the line in his log
RecruitSay(id,const Fmt[],any:...)
{
	new Text[160]
	vformat(Text,159,Fmt,3)
	if(Text[0] >= 'a' && Text[0] <= 'z')
		Text[0] -= 32
	client_print(id,h9vgui_supported(id) && h9_look_on(id) ? print_console : print_chat,"[ARP] %s",Text)
	h9vgui_notice(id,"arp.recruit",H9V_NOTICE_BANNER,Text,4.0,0.5,255,190,120,-1.0,NOTICE_Y)
}

// H9: whether the player stands on a side the office's is against: the other one of the Republic and the Insurrection, or a side at war with it
bool:RecruitEnemy(id,Team)
{
	new Side = ARP_H9_SideOf(id)
	if(Side <= 0 || Side == Team || Team < 1 || Team > 2)
		return false
	if((Side == 1 || Side == 2) && Side != Team)
		return true
	return ARP_H9_Relation(Side,Team) == H9_REL_WAR
}

public RecruiterHandle(id,Ent)
{
	ShopShut(id,true)
	g_MenuPage[id] = 0
	Recruiter(id,Ent)
}

Recruiter(id,Ent)
{
	new Npc = FindNpc(Ent)

	g_CurNpc[id] = Npc
	g_CurNpcId[id] = Ent

	if(!get_pcvar_num(p_Recruit))
	{
		client_print(id,print_chat,"[ARP] This office is not hiring.")
		return
	}

	new Results[1]
	if(!RecruitJob(id,Npc,Ent,Results))
		return

	// short lines: the menu panel cuts a line at about 30 characters
	new JobName[33],Line[96],Faction[40]
	ARP_GetJobName(Results[0],JobName,32)

	// an enemy is sent away; one who is not a member is offered the post alone, a member everything the office gives its own
	new Team = RecruitTeamOf(ARP_GetJobAccess(Results[0]))
	RecruitFactionName(Team,Faction,39)
	if(RecruitEnemy(id,Team))
	{
		RecruitSay(id,"%s does not deal with its enemies.",Faction)
		return
	}
	new bool:Member = RecruitTeamOf(ARP_GetJobAccess(ARP_GetUserJobId(id))) == Team

	new Menu = menu_create("ARP Recruiting","RecruiterMenuHandle")
	format(Line,95,"Join as %s ($%d/hr)",JobName,ARP_H9_PerHour(ARP_GetJobSalary(Results[0])))
	menu_additem(Menu,Line,"1")
	if(!Member)
	{
		arpvgui_menu_display(id,Menu,"arpnpc.recruit","ARP Recruiting","RecruiterMenuHandle")
		return
	}
	if(RecruitRank("H9Rank_Offers",id,Team))
		menu_additem(Menu,"Ranks and promotion","6")
	menu_additem(Menu,"Leave the faction","2")
	// the free things together (uniform, equipment), then what is bought: the writ, the turret, the shielding
	menu_additem(Menu,"Get your uniform (free)","3")

	// grey until the time is up; a press then says how long
	if(get_pcvar_num(p_Enlist) > 0)
	{
		new Left = EnlistLeft(id)
		if(Left > 0)
			format(Line,95,"Equipment (in %d min)",(Left + 59) / 60)
		else
			copy(Line,95,"Enlistment equipment (free)")
		menu_additem(Menu,Line,"5",0,Left > 0 ? arpvgui_dim() : -1)
	}

	new Cost = RecruitWrit("H9Writ_Price")
	if(Cost >= 0)
	{
		format(Line,95,"Writ of Cassus Belli - $%d",Cost)
		menu_additem(Menu,Line,"4")
	}

	Cost = RecruitWrit("H9Turret_Price",_,_,"ARP_H9Turrets.amxx")
	if(Cost >= 0)
	{
		format(Line,95,"Faction turret - $%d",Cost)
		menu_additem(Menu,Line,"8")
	}

	Cost = RecruitWrit("H9Shield_Price",_,_,"ARP_H9Shielding.amxx")
	if(Cost >= 0)
	{
		format(Line,95,"Shielding (Green) - $%d",Cost)
		menu_additem(Menu,Line,"7")
	}

	Cost = RecruitWrit("H9Mech_Price",_,_,"ARP_H9Mech.amxx")
	if(Cost >= 0)
	{
		format(Line,95,"Mech - $%d",Cost)
		menu_additem(Menu,Line,"9")
	}

	arpvgui_menu_display(id,Menu,"arpnpc.recruit","ARP Recruiting","RecruiterMenuHandle")
}

public RecruiterMenuHandle(id,Menu,Item)
{
	// the ranks, the writ and the equipment are not always in it: an entry is known by its number, not by its place
	new Access,Info[4],Text[4],Callback
	if(Item >= 0)
	{
		menu_item_getinfo(Menu,Item,Access,Info,3,Text,3,Callback)
		Item = str_to_num(Info) - 1
	}
	menu_destroy(Menu)

	if(Item == MENU_EXIT || !ARP_NpcDistance(id,g_CurNpcId[id]))
		return

	if(!get_pcvar_num(p_Recruit))
	{
		client_print(id,print_chat,"[ARP] This office is not hiring.")
		return
	}

	new Npc = g_CurNpc[id],Results[1]
	if(!RecruitJob(id,Npc,g_CurNpcId[id],Results))
		return

	// H9: the side may have changed since the menu opened: an enemy is sent away, the rest is for members (the join itself is not)
	new Office = RecruitTeamOf(ARP_GetJobAccess(Results[0])),Named[40]
	RecruitFactionName(Office,Named,39)
	if(RecruitEnemy(id,Office))
	{
		RecruitSay(id,"%s does not deal with its enemies.",Named)
		return
	}
	if(Item != 0 && Item != 1 && RecruitTeamOf(ARP_GetJobAccess(ARP_GetUserJobId(id))) != Office)
	{
		RecruitSay(id,"That is for members of %s. Join first.",Named)
		return
	}

	if(Item == 2)
	{
		new Team = RecruitTeamOf(ARP_GetJobAccess(Results[0]))
		if(RecruitTeamOf(ARP_GetJobAccess(ARP_GetUserJobId(id))) == Team)
			RecruitUniform(id,Team)
		else
			RecruitSay(id,"Uniforms are for members. Join first.")
		return
	}

	if(Item == 3)
	{
		RecruitWrit("H9Writ_Buy",id,RecruitTeamOf(ARP_GetJobAccess(Results[0])))
		return
	}

	if(Item == 5)
	{
		RecruitRank("H9Rank_Menu",id,RecruitTeamOf(ARP_GetJobAccess(Results[0])))
		return
	}

	if(Item == 6)
	{
		RecruitWrit("H9Shield_Buy",id,RecruitTeamOf(ARP_GetJobAccess(Results[0])),"ARP_H9Shielding.amxx")
		return
	}

	if(Item == 7)
	{
		RecruitWrit("H9Turret_Buy",id,RecruitTeamOf(ARP_GetJobAccess(Results[0])),"ARP_H9Turrets.amxx")
		return
	}

	if(Item == 8)
	{
		RecruitWrit("H9Mech_Buy",id,RecruitTeamOf(ARP_GetJobAccess(Results[0])),"ARP_H9Mech.amxx")
		return
	}

	if(Item == 4)
	{
		if(RecruitTeamOf(ARP_GetJobAccess(ARP_GetUserJobId(id))) == RecruitTeamOf(ARP_GetJobAccess(Results[0])))
			EnlistGive(id)
		else
			RecruitSay(id,"The equipment is for members. Join first.")
		return
	}

	new Float:Now = get_gametime()
	if(Now < g_RecruitAt[id])
	{
		client_print(id,print_chat,"[ARP] Come back in %d seconds.",floatround(g_RecruitAt[id] - Now,floatround_ceil))
		return
	}

	new Job = Results[0],NpcTeam = RecruitTeamOf(ARP_GetJobAccess(Job)),MyJob = ARP_GetUserJobId(id)
	new MyTeam = RecruitTeamOf(ARP_GetJobAccess(MyJob)),Faction[40],Other[40],JobName[33],Name[33],Authid[36],Bounty,Why[128]
	RecruitFactionName(NpcTeam,Faction,39)
	ARP_GetJobName(Job,JobName,32)
	get_user_name(id,Name,32)
	get_user_authid(id,Authid,35)

	if(Item == 0)
	{
		// joining: a Proletarian only; a member of the other faction leaves it first, at its own office, and a member of a player-made faction leaves that
		new Mine = ARP_H9_FactionOf(id),Title[33]
		if(MyJob == Job)
			RecruitSay(id,"You are %s of %s already.",JobName,Faction)
		else if(MyTeam == NpcTeam)
			RecruitSay(id,"You serve %s already. Your rank comes from your superiors, or from your reputation: Ranks and promotion.",Faction)
		else if(MyTeam != 3)
		{
			RecruitFactionName(MyTeam,Other,39)
			RecruitSay(id,"You serve %s. Leave that service first, at its own recruiting office.",Other)
		}
		else if(Mine > 0)
		{
			if(!ARP_H9_FactionTitle(Mine,Title,32))
				copy(Title,32,"your faction")
			RecruitSay(id,"You are a member of %s. Leave it first, then come back.",Title)
		}
		else if((Bounty = RecruitBounty(id,NpcTeam)) > 0)
			RecruitSay(id,"You are wanted by %s (%d). Come back when that is settled: /paybounty, or wait until it is gone.",Faction,Bounty)
		else if(!RecruitTakes(id,NpcTeam,Why))
			RecruitSay(id,"%s",Why)
		else
		{
			ARP_SetUserJobId(id,Job)
			client_print(id,print_chat,"[ARP] You have joined %s as %s.",Faction,JobName)
			npc_tells(id,TELL_JOIN)
			if(get_cvar_num("arp_h9_uniforms"))
				client_print(id,print_chat,"[ARP] This office also has your uniform. It is free.")
			ARP_Log("Recruit: ^"%s<%d><%s><>^" joins %s as %s",Name,get_user_userid(id),Authid,Faction,JobName)
			g_RecruitAt[id] = Now + get_pcvar_float(p_RecruitWait)
		}
	}
	else
	{
		// leaving, for a member of this office's faction; an admin's arp_setjob and arp_fire still remove anyone
		if(MyTeam == 3)
			client_print(id,print_chat,"[ARP] You are not in any faction.")
		else if(MyTeam != NpcTeam)
			client_print(id,print_chat,"[ARP] You do not serve here.")
		else
		{
			new Unemployed[1]
			if(!ARP_FindJobId("Unemployed",Unemployed,1))
			{
				client_print(id,print_chat,"[ARP] There has been an internal error. Please inform the administrator of this problem.")
				return
			}

			ARP_SetUserJobId(id,Unemployed[0])
			client_print(id,print_chat,"[ARP] You have left %s and are now unemployed.",Faction)
			npc_tells(id,TELL_LEAVE)
			ARP_Log("Recruit: ^"%s<%d><%s><>^" leaves %s",Name,get_user_userid(id),Authid,Faction)
			g_RecruitAt[id] = Now + get_pcvar_float(p_RecruitWait)
		}
	}
}

public client_disconnected(id)
{
	ShopShut(id,false)
	g_RecruitAt[id] = 0.0
	g_EnlistAt[id] = 0
	g_EnlistSeq[id]++
	BankShut(id,false)
}

// ---- H9: the recruiting offices' equipment ----------------------------------------------------------------------------------------------------------
// The time of the last issue belongs to the character: in the central database with its other data (ARP_H9Central asks H9Central_EnlistGet at each save and
// tells H9Central_EnlistLoad at each load), and in this server's table arp_h9_enlist for a local one.

// the seconds until he may have it again. A clock that was set back never makes it longer than the whole time
EnlistLeft(id)
{
	new Wait = get_pcvar_num(p_Enlist) * 60
	if(Wait < 1 || !g_EnlistAt[id])
		return 0

	return clamp(g_EnlistAt[id] + Wait - get_systime(),0,Wait)
}

EnlistGive(id)
{
	if(get_pcvar_num(p_Enlist) < 1 || !is_user_alive(id))
		return

	new Left = EnlistLeft(id)
	if(Left > 0)
	{
		client_print(id,print_chat,"[ARP] You can have new equipment in %d minutes.",(Left + 59) / 60)
		return
	}

	// all of it or nothing
	new Kit[256],One[64],Count[8],Items[12],Had[12],Num,bool:Full
	get_pcvar_string(p_EnlistKit,Kit,255)
	while(Kit[0] && Num < sizeof Items && !Full)
	{
		new Rest[256]
		strtok(Kit,One,63,Rest,255,';')
		copy(Kit,255,Rest)
		new Colon = contain(One,":")
		Count[0] = 0
		if(Colon >= 0)
		{
			copy(Count,7,One[Colon + 1])
			One[Colon] = 0
		}
		trim(One)
		if(!One[0])
			continue

		new Item = ARP_ItemByKey(One),Give = max(1,str_to_num(Count))
		if(Item < 1)
		{
			log_amx("[ARP] arp_h9_enlist_kit: this map has no item ^"%s^": it is left out",One)
			continue
		}
		if(ARP_InvRoom(id,Item,Give) < Give)
		{
			Full = true
			break
		}

		Items[Num] = Item
		Had[Num] = ARP_GetUserItemNum(id,Item)
		ARP_SetUserItemNum(id,Item,Had[Num] + Give)
		if(ARP_GetUserItemNum(id,Item) != Had[Num] + Give)
			Full = true
		Num++
	}

	if(Full)
	{
		while(--Num >= 0)
			ARP_SetUserItemNum(id,Items[Num],Had[Num])
		client_print(id,print_chat,"[ARP] You have no room for the equipment. Make some in your inventory first.")
		return
	}
	if(!Num)
	{
		client_print(id,print_chat,"[ARP] This office has no equipment.")
		return
	}

	g_EnlistAt[id] = get_systime()
	EnlistSave(id)
	ARP_SaveUser(id)

	new Name[33],Authid[36]
	get_user_name(id,Name,32)
	get_user_authid(id,Authid,35)
	ARP_Log("Recruit: ^"%s<%d><%s><>^" is given the enlistment equipment",Name,get_user_userid(id),Authid)
	Bought(id,"Your equipment is in your inventory. You can have more in %d minutes.",get_pcvar_num(p_Enlist))
}

// the key of his character in this server's tables, ready for a query; false for an authid ARP saves no character under
bool:EnlistKey(id,Key[72])
{
	new Authid[36]
	get_user_authid(id,Authid,35)
	ARP_GetUserKey(id,Key,35)
	if(!Key[0] || (equal(Key,Authid) && (containi(Authid,"PENDING") != -1 || containi(Authid,"LAN") != -1 || equali(Authid,"STEAM_0:0") || containi(Authid,"UNKNOWN") != -1)))
		return false
	ARP_SqlEscape(Key,71)

	return true
}

EnlistTable()
{
	if(g_EnlistTable)
		return

	g_EnlistTable = true
	ARP_CleverQuery(ARP_SqlHandle(),"EnlistDone","CREATE TABLE IF NOT EXISTS arp_h9_enlist (authid VARCHAR(36) NOT NULL PRIMARY KEY,given INT(11))")
}

EnlistSave(id)
{
	new Key[72],Query[200]
	if(is_user_bot(id) || ARP_SqlHandle() == Empty_Handle || !EnlistKey(id,Key))
		return

	EnlistTable()
	formatex(Query,199,"REPLACE INTO arp_h9_enlist VALUES ('%s','%d')",Key,g_EnlistAt[id])
	ARP_CleverQuery(ARP_SqlHandle(),"EnlistDone",Query)
}

public EventEnlistReady(Name[],Data[],Len)
{
	new id = Data[0],Key[72],Query[200],Ask[2]
	if(id < 1 || id > MAX_PLAYERS)
		return PLUGIN_CONTINUE

	g_EnlistAt[id] = 0
	g_EnlistSeq[id]++
	if(get_pcvar_num(p_Enlist) < 1 || !is_user_connected(id) || is_user_bot(id) || ARP_SqlHandle() == Empty_Handle || !EnlistKey(id,Key))
		return PLUGIN_CONTINUE

	EnlistTable()
	formatex(Query,199,"SELECT given FROM arp_h9_enlist WHERE authid='%s'",Key)
	Ask[0] = id
	Ask[1] = g_EnlistSeq[id]
	ARP_CleverQuery(ARP_SqlHandle(),"EnlistAnswer",Query,Ask,2)

	return PLUGIN_CONTINUE
}

public EnlistAnswer(FailState,Handle:Query,Error[],Errcode,Data[],DataSize)
{
	if(FailState != TQUERY_SUCCESS)
	{
		log_amx("[ARP] arp_h9_enlist: %s",Error)
		return
	}

	new id = Data[0]
	if(g_EnlistSeq[id] == Data[1] && SQL_NumResults(Query))
		g_EnlistAt[id] = max(g_EnlistAt[id],SQL_ReadResult(Query,0))
}

public EnlistDone(FailState,Handle:Query,Error[],Errcode,Data[],DataSize)
	if(FailState != TQUERY_SUCCESS)
		log_amx("[ARP] arp_h9_enlist: %s",Error)

// ARP_H9Central (callfunc)
public H9Central_EnlistGet(id,Text[],Len)
{
	Text[0] = 0
	if(id < 1 || id > MAX_PLAYERS || EnlistLeft(id) < 1)
		return 0

	return num_to_str(g_EnlistAt[id],Text,Len)
}

public H9Central_EnlistLoad(id,const Text[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	g_EnlistSeq[id]++
	g_EnlistAt[id] = max(0,str_to_num(Text))

	return 1
}

// ---- H9: what the salesmen buy, and their prices --------------------------------------------------------------------------------------------------
// arp_h9_shopbuy: a salesman buys what his npcs.ini block lists with  buy "Item_Name price" , and his menu has Buy and Sell.
// arp_h9_market: each item has a level at each salesman, a part of the prices npcs.ini gives, the same for both. It drifts between arp_h9_market_min and _max,
// a purchase raises it, a sale lowers it. The levels are kept in data\h9_market_<map>.txt, and the time the map was away is made up for.

mkt_add(Npc,Item,Pay)
{
	new Row[MKT],Index = mkt_row(Npc,Item)
	if(Index >= 0)
	{
		ArrayGetArray(g_Mkt,Index,Row)
		if(Pay)
		{
			Row[M_PAY] = Pay
			ArraySetArray(g_Mkt,Index,Row)
		}
		return
	}

	Row[M_NPC] = Npc
	Row[M_ITEM] = Item
	Row[M_PAY] = Pay
	Row[M_LEVEL] = _:1.0
	Row[M_GOAL] = _:1.0
	ArrayPushArray(g_Mkt,Row)
}

mkt_row(Npc,Item)
{
	for(new i,Num = ArraySize(g_Mkt);i < Num;i++)
		if(ArrayGetCell(g_Mkt,i,M_NPC) == Npc && ArrayGetCell(g_Mkt,i,M_ITEM) == Item)
			return i

	return -1
}

// a line  buy "Item_Name price"  of npcs.ini, or  buy "* percent" : anything else, for that part of its price. All of that has one level, in the row of item 0.
// False: it is another line
bool:mkt_line(const Line[])
{
	new Text[128],Word[8],Item[40],Price[12]
	copy(Text,127,Line)
	trim(Text)
	if(!equali(Text,"buy",3) || (Text[3] != ' ' && Text[3] != '^t'))
		return false

	parse(Text,Word,7,Text,127)
	remove_quotes(Text)
	parse(Text,Item,39,Price,11)
	if(equal(Item,"*"))
	{
		g_BuyAny[g_NpcNum] = clamp(str_to_num(Price),0,50)
		mkt_add(g_NpcNum,0,0)
		return true
	}
	// H9: gear of the adventure is named by its key ("ammo_special#0"), which keeps its underscore
	if(contain(Item,"#") != -1)
	{
		new Gear = ARP_ItemByKey(Item)
		if(Gear < 1)
			ARP_Log("npcs.ini: a salesman buys %s, which is no gear (arp_h9_gear 1 makes it).",Item)
		else if(str_to_num(Price) > 0)
			mkt_add(g_NpcNum,Gear,str_to_num(Price))

		return true
	}

	while(replace(Item,39,"_"," ")) { }

	// the item of exactly this name, or else the first whose name has it, as for what he sells: "Skorpion" is the vz. 61 "Skorpion"
	new Results[32],Num = ARP_FindItemId(Item,Results,32),Name[33]
	for(new i;i < min(Num,32);i++)
	{
		ARP_GetItemName(Results[i],Name,32)
		if(equali(Name,Item))
		{
			if(str_to_num(Price) > 0)
				mkt_add(g_NpcNum,Results[i],str_to_num(Price))
			return true
		}
	}

	if(Num < 1)
		ARP_Log("npcs.ini: a salesman buys %s, which is no item.",Item)
	else if(str_to_num(Price) > 0)
		mkt_add(g_NpcNum,Results[0],str_to_num(Price))
	return true
}

// what he sells has a level too; licences have none
mkt_sold()
{
	for(new Npc;Npc < g_NpcNum;Npc++)
	{
		for(new i = 1;i < g_ItemNum[Npc];i++)
			if(ARP_ValidItemId(g_Selling[Npc][i][ITEMID]))
				mkt_add(Npc,g_Selling[Npc][i][ITEMID],0)
		for(new i;i < g_WeaponNum[Npc][0];i++)
			mkt_add(Npc,g_NonRestricted[Npc][i][ITEMID],0)
		for(new i;i < g_WeaponNum[Npc][1];i++)
			mkt_add(Npc,g_Restricted[Npc][i][ITEMID],0)
	}
}

// an item whose name holds one of the words of arp_h9_market_fixed keeps its price
bool:mkt_fixed(Item)
{
	new Words[192],Word[40],Name[33]
	if(Item < 1)
		return false
	if(Item == g_CloneItem || Item == g_PickItem)
		return true
	get_pcvar_string(p_MktFixed,Words,191)
	ARP_GetItemName(Item,Name,32)
	while(Words[0])
	{
		strtok(Words,Word,39,Words,191,',')
		trim(Word)
		trim(Words)
		if(Word[0] && containi(Name,Word) != -1)
			return true
	}

	return false
}

Float:mkt_min()
	return floatclamp(get_pcvar_float(p_MktMin) / 100.0,0.05,1.0)

Float:mkt_max()
	return floatclamp(get_pcvar_float(p_MktMax) / 100.0,1.0,10.0)

Float:mkt_level(Npc,Item)
{
	if(!g_MktUp || !get_pcvar_num(p_Market))
		return 1.0

	new Index = mkt_row(Npc,Item)
	if(Index < 0 || mkt_fixed(Item) || g_Steady[Npc])
		return 1.0

	return floatclamp(Float:ArrayGetCell(g_Mkt,Index,M_LEVEL),mkt_min(),mkt_max())
}

mkt_price(Npc,Item,Normal)
{
	// H9: Cloning Insurance costs arp_h9_cloning_price wherever it is sold
	if(Item > 0 && Item == g_CloneItem && Normal > 0)
		return max(1,get_pcvar_num(p_ClonePrice))
	// H9: the Electronic Lockpick costs arp_h9_elockpick_price wherever it is sold
	if(Item > 0 && Item == g_PickItem && Normal > 0)
		return max(1,get_cvar_num("arp_h9_elockpick_price"))

	return Normal > 0 ? max(1,floatround(Normal * mkt_level(Npc,Item))) : Normal
}

// H9: Cloning Insurance covers one life: a character holds one policy at most
bool:clone_refused(id,Item)
{
	if(!Item || Item != g_CloneItem || ARP_GetUserItemNum(id,Item) < 1)
		return false

	ShopSay(id,false,"You already hold a Cloning Insurance policy. One covers one life: it is used up when it brings you back.")

	return true
}

// a menu line's end, behind the price
mkt_mark(Npc,Item,Mark[],Len)
{
	new Float:Level = mkt_level(Npc,Item)
	copy(Mark,Len,Level >= 1.1 ? " (high)" : Level <= 0.9 ? " (low)" : "")
}

mkt_traded(Npc,Item,Num)
{
	new Index = mkt_row(Npc,Item)
	if(Index < 0 || !g_MktUp || !get_pcvar_num(p_Market) || mkt_fixed(Item) || g_Steady[Npc])
		return

	g_MktVer++
	new Float:Level = mkt_level(Npc,Item) + Num * get_pcvar_float(p_MktTrade) / 100.0
	ArraySetCell(g_Mkt,Index,_:floatclamp(Level,mkt_min(),mkt_max()),M_LEVEL)
}

// the lowest price npcs.ini has him sell it for, 0: he does not
mkt_normal(Npc,Item)
{
	new Low
	if(Item < 1)
		return 0
	for(new i = 1;i < g_ItemNum[Npc];i++)
		if(g_Selling[Npc][i][ITEMID] == Item && (!Low || g_Selling[Npc][i][COST] < Low))
			Low = max(1,g_Selling[Npc][i][COST])
	for(new i;i < g_WeaponNum[Npc][0];i++)
		if(g_NonRestricted[Npc][i][ITEMID] == Item && (!Low || g_NonRestricted[Npc][i][COST] < Low))
			Low = max(1,g_NonRestricted[Npc][i][COST])
	for(new i;i < g_WeaponNum[Npc][1];i++)
		if(g_Restricted[Npc][i][ITEMID] == Item && (!Low || g_Restricted[Npc][i][COST] < Low))
			Low = max(1,g_Restricted[Npc][i][COST])

	return Low
}

// What he pays for Num of them now: each one sold lowers the price of the next. Never more than nine tenths of what he asks for it himself
mkt_pay(Npc,Item,Num)
{
	new Index = mkt_row(Npc,Item)
	if(Index < 0)
		return 0

	new Pay = ArrayGetCell(g_Mkt,Index,M_PAY),Normal = mkt_normal(Npc,Item),Total
	new Float:Level = mkt_level(Npc,Item),Float:Step
	if(g_MktUp && get_pcvar_num(p_Market) && !mkt_fixed(Item) && !g_Steady[Npc])
		Step = get_pcvar_float(p_MktTrade) / 100.0

	new Float:Low = floatmin(mkt_min(),Level)
	for(new i;i < Num;i++)
	{
		new One = floatround(Pay * Level,floatround_floor)
		if(Normal)
			One = min(One,floatround(Normal * Level * 0.9,floatround_floor))
		Total += One
		Level = floatmax(Low,Level - Step)
	}

	return Total
}

// The weapon item a salesman takes one of the adventure's weapons for ("gun_m4#8f3a21bc-30" as a Colt M4A1), 0: it is none. Worth: the part of that item's price
// the piece is worth, by its rating and its condition, as msscript works it out (msscript_gear_worth: from 0.6 for a low rating to 2.2 for the best, times its
// condition, a fifth for a broken one); without msscript the condition alone
mkt_gear(Item,&Float:Worth)
{
	new Key[64],Mark
	Worth = 1.0
	if(!ARP_GetItemKey(Item,Key,63) || (Mark = contain(Key,"#")) < 1)
		return 0

	new As = mkt_ask("H9_WeaponItem",mkt_ask("H9_WeaponKin",mkt_ask("H9_WeaponOfItem",Item)))
	if(As < 1)
		return 0

	if(mkt_worth(Key,Worth))
		return As

	new Wear = contain(Key[Mark],"-")
	if(Wear > 0)
		Worth = 1.0 - 0.8 * ((strtol(Key[Mark + Wear + 1],_,16) >> 4) & 15) / 15.0

	return As
}

// What msscript says a piece of gear is worth against the plain item (msscript_gear_worth, its gearshare.cpp and salecalc.h): false when it says nothing
bool:mkt_worth(const Key[],&Float:Worth)
{
	static Got
	if(!Got)
		Got = get_cvar_pointer("msscript_gear_got")
	if(!Got)
		return false

	set_pcvar_string(Got,"")
	server_cmd("msscript_gear_worth ^"%s^"",Key)
	server_exec()

	new Said[16]
	get_pcvar_string(Got,Said,15)
	new Num = str_to_num(Said)
	if(Num <= 0)
		return false

	Worth = Num / 1000.0
	// "1250 1": it was made at a crafting bench
	if(contain(Said," 1") != -1)
		Worth *= clamp(get_pcvar_num(p_CraftPart),0,100) / 100.0
	return true
}

// Gear that was made at a crafting bench: msscript marks its roll for good, its fourth and fifth bit are 2 ("gun_ak47#8f3a21b4-30"; rolls.h MSRoll_BenchMade)
bool:mkt_bench(Item)
{
	new Key[64],End
	ARP_GetItemKey(Item,Key,63)
	new Mark = contain(Key,"#")
	if(Mark < 1)
		return false

	Key[Mark] = ' '
	End = contain(Key,"-")
	if(End < 0)
		End = strlen(Key)
	if(End - Mark < 3)
		return false
	Key[End] = 0

	return (strtol(Key[End - 2],_,16) >> 3 & 3) == 2
}

mkt_ask(const Function[],Value)
{
	if(Value < 1 || is_plugin_loaded("ARP_TS.amxx",true) == INVALID_PLUGIN_ID || callfunc_begin(Function,"ARP_TS.amxx") != 1)
		return 0

	callfunc_push_int(Value)
	return callfunc_end()
}

// What an item is worth to a salesman who buys anything, before his percent: the lowest price a salesman of the map asks for it; when nobody sells it, the lowest
// one pays for it. Part false: nobody does either, and the number is what he pays
any_price(Item,&bool:Part)
{
	new Low
	Part = true
	for(new Npc;Npc < g_NpcNum;Npc++)
	{
		new Normal = mkt_normal(Npc,Item)
		for(new i;i < g_WeaponNum[Npc][2];i++)
			if(g_Licenses[Npc][i][ITEMID] == Item)
				Normal = max(1,g_Licenses[Npc][i][COST])
		if(Normal && (!Low || Normal < Low))
			Low = Normal
	}

	for(new i,Num = Low ? 0 : ArraySize(g_Mkt);i < Num;i++)
	{
		new Pay = ArrayGetCell(g_Mkt,i,M_ITEM) == Item ? ArrayGetCell(g_Mkt,i,M_PAY) : 0
		if(Pay && (!Low || Pay < Low))
			Low = Pay
	}
	if(Low)
		return Low

	// a recruiter gives a uniform away
	new Name[33]
	Part = false
	ARP_GetItemName(Item,Name,32)

	return containi(Name,"Uniform") != -1 ? 1 : ANY_PAY
}

// anything but what stays with its owner (a quest item) and the title to a ship
bool:any_takes(Npc,Item)
{
	if(!g_BuyAny[Npc] || !get_pcvar_num(p_ShopBuy) || !ARP_ValidItemId(Item))
		return false

	new Name[33]
	ARP_GetItemName(Item,Name,32)
	if(containi(Name,"Deed") != -1)
		return false

	if(is_plugin_loaded("ARP_Inventory.amxx",true) == INVALID_PLUGIN_ID || callfunc_begin("H9_QuestItem","ARP_Inventory.amxx") != 1)
		return true
	callfunc_push_int(Item)

	return callfunc_end() == 0
}

// What he pays for Num of it now, at least 1 for each. An adventure weapon is worth what its kind is, less for its condition
any_pay(Npc,Item,Num)
{
	new Float:Worth,As = mkt_gear(Item,Worth),bool:Part,Price = any_price(As ? As : Item,Part)
	new Float:Level = mkt_level(Npc,0),Float:Low = floatmin(mkt_min(),Level),Float:Step,Total
	if(g_MktUp && get_pcvar_num(p_Market) && !g_Steady[Npc])
		Step = get_pcvar_float(p_MktTrade) / 100.0

	for(new i;i < Num;i++)
	{
		Total += max(1,floatround(Price * Worth * Level * (Part ? g_BuyAny[Npc] / 100.0 : 1.0),floatround_floor))
		Level = floatmax(Low,Level - Step)
	}

	return Total
}

bool:mkt_buys(Npc)
{
	if(!get_pcvar_num(p_ShopBuy))
		return false

	if(g_BuyAny[Npc])
		return true

	for(new i,Num = ArraySize(g_Mkt);i < Num;i++)
		if(ArrayGetCell(g_Mkt,i,M_NPC) == Npc && ArrayGetCell(g_Mkt,i,M_PAY) > 0)
			return true

	return false
}

mkt_drift(Steps)
{
	new Float:Low = mkt_min(),Float:High = mkt_max()
	g_MktVer++
	for(new i,Num = ArraySize(g_Mkt);i < Num;i++)
	{
		new Float:Level = Float:ArrayGetCell(g_Mkt,i,M_LEVEL),Float:Goal = Float:ArrayGetCell(g_Mkt,i,M_GOAL)
		for(new s;s < Steps;s++)
		{
			if(random_num(1,100) <= 15)
				Goal = mkt_goal(Low,High)
			Level += (Goal - Level) * 0.25
		}
		ArraySetCell(g_Mkt,i,_:floatclamp(Level,Low,High),M_LEVEL)
		ArraySetCell(g_Mkt,i,_:Goal,M_GOAL)
	}
}

// as often under the normal price as over it
Float:mkt_goal(Float:Low,Float:High)
	return random_num(0,1) ? random_float(1.0,High) : random_float(Low,1.0)

public MktTick()
{
	if(!get_pcvar_num(p_Market) || !ArraySize(g_Mkt))
		return

	new Now = get_systime(),Every = max(10,get_pcvar_num(p_MktEvery))
	if(!g_MktUp)
	{
		mkt_load()
		g_MktUp = true
	}
	if(g_MktAt > Now)
		g_MktAt = Now

	new Steps = (Now - g_MktAt) / Every
	if(Steps < 1)
		return

	g_MktAt += Steps * Every
	mkt_drift(min(Steps,100))
	mkt_save()
}

mkt_file(File[],Len)
{
	new Map[64]
	get_mapname(Map,63)
	get_datadir(File,Len)
	format(File,Len,"%s/h9_market_%s.txt",File,Map)
}

// the salesman's name, which of that name he is on this map, and the item
mkt_key(Index,Key[],Len)
{
	new Npc = ArrayGetCell(g_Mkt,Index,M_NPC),Name[33],Other[33],Item[33],Nth = 1
	ARP_GetNpcName(g_NpcId[Npc],Name,32)
	for(new i;i < Npc;i++)
	{
		ARP_GetNpcName(g_NpcId[i],Other,32)
		if(equal(Name,Other))
			Nth++
	}
	if(ArrayGetCell(g_Mkt,Index,M_ITEM))
		ARP_GetItemName(ArrayGetCell(g_Mkt,Index,M_ITEM),Item,32)
	else
		copy(Item,32,"*")
	formatex(Key,Len,"%s#%d|%s",Name,Nth,Item)
	while(replace(Key,Len,"^"","")) { }
}

mkt_load()
{
	// kept for the save at the map's end, when the salesmen are gone
	g_MktKeys = ArrayCreate(96)

	new Trie:Keys = TrieCreate(),Key[96],Float:Low = mkt_min(),Float:High = mkt_max(),Num = ArraySize(g_Mkt)
	for(new i;i < Num;i++)
	{
		mkt_key(i,Key,95)
		ArrayPushString(g_MktKeys,Key)
		TrieSetCell(Keys,Key,i)

		// a new one starts anywhere
		new Float:Goal = mkt_goal(Low,High)
		ArraySetCell(g_Mkt,i,_:Goal,M_LEVEL)
		ArraySetCell(g_Mkt,i,_:Goal,M_GOAL)
	}
	g_MktAt = get_systime()

	new Path[128],Line[192],Level[16],Goal[16],Index
	mkt_file(Path,127)
	new File = fopen(Path,"rt")
	if(File)
	{
		while(!feof(File))
		{
			fgets(File,Line,191)
			trim(Line)
			Level[0] = 0
			Goal[0] = 0
			parse(Line,Key,95,Level,15,Goal,15)
			if(equal(Key,"at"))
				g_MktAt = str_to_num(Level)
			else if(Goal[0] && str_to_float(Level) > 0.0 && TrieGetCell(Keys,Key,Index))
			{
				ArraySetCell(g_Mkt,Index,_:floatclamp(str_to_float(Level),Low,High),M_LEVEL)
				ArraySetCell(g_Mkt,Index,_:floatclamp(str_to_float(Goal),Low,High),M_GOAL)
			}
		}
		fclose(File)
	}
	TrieDestroy(Keys)
}

mkt_save()
{
	new Path[128],Key[96]
	mkt_file(Path,127)
	new File = fopen(Path,"wt")
	if(!File)
		return

	fprintf(File,"at %d^n",g_MktAt)
	for(new i,Num = ArraySize(g_Mkt);i < Num;i++)
	{
		ArrayGetString(g_MktKeys,i,Key,95)
		fprintf(File,"^"%s^" %.4f %.4f^n",Key,Float:ArrayGetCell(g_Mkt,i,M_LEVEL),Float:ArrayGetCell(g_Mkt,i,M_GOAL))
	}
	fclose(File)
}

public plugin_end()
	if(g_MktUp)
		mkt_save()

// arp_h9_market_show [part of a salesman's name]
public CmdMktShow()
{
	new Want[33],Name[33],Item[33]
	read_args(Want,32)
	trim(Want)
	remove_quotes(Want)
	trim(Want)
	server_print("market: %s, %d prices, the salesmen %s",g_MktUp && get_pcvar_num(p_Market) ? "on" : "off",ArraySize(g_Mkt),get_pcvar_num(p_ShopBuy) ? "buy" : "do not buy")
	for(new i,Num = ArraySize(g_Mkt);i < Num;i++)
	{
		new Npc = ArrayGetCell(g_Mkt,i,M_NPC),Id = ArrayGetCell(g_Mkt,i,M_ITEM)
		ARP_GetNpcName(g_NpcId[Npc],Name,32)
		if(Want[0] && containi(Name,Want) == -1)
			continue
		// a steady salesman (npcs.ini's  steady "1") says steady in place of his level
		new Level[12]
		if(g_Steady[Npc])
			copy(Level,11,"steady")
		else
			formatex(Level,11,"level %d",floatround(mkt_level(Npc,Id) * 100.0))
		if(!Id)
		{
			server_print("%s: anything else %s, pays %d percent of its price",Name,Level,g_BuyAny[Npc])
			continue
		}
		ARP_GetItemName(Id,Item,32)
		new Normal = mkt_normal(Npc,Id)
		server_print("%s: %s %s, sells for %d (normal %d), pays %d (normal %d)",Name,Item,Level,mkt_price(Npc,Id,Normal),Normal,
			mkt_pay(Npc,Id,1),ArrayGetCell(g_Mkt,i,M_PAY))
	}

	return PLUGIN_HANDLED
}

// arp_h9_market_step [how many]
public CmdMktStep()
{
	new Arg[8]
	read_argv(1,Arg,7)
	MktTick()
	if(!g_MktUp)
		server_print("market: off")
	else
	{
		mkt_drift(clamp(str_to_num(Arg),1,1000))
		mkt_save()
		server_print("market: the prices have moved")
	}

	return PLUGIN_HANDLED
}

// the first menu of a salesman who buys: 3 is what his own list starts with otherwise
ShopFront(id,Ent,Doc)
{
	new Npc = FindNpc(Ent),Line[64]

	g_CurNpc[id] = Npc
	g_CurNpcId[id] = Ent
	g_FrontDoc[id] = Doc

	if(!Doc && g_ItemNum[Npc] < 2 && !g_RobProfile[Npc][0])
	{
		SellMenu(id)
		return
	}

	new Title[40]
	TaxTitle(id,Doc ? "ARP Doctor" : "ARP Shop",Title,39)
	new Menu = menu_create(Title,"ShopFrontHandle")
	menu_additem(Menu,"Buy","1")
	SellTitle(id,Line,63)
	menu_additem(Menu,Line,"2")
	if(Doc && g_Heal[Npc] >= 0)
	{
		format(Line,63,"* Heal Me ($%d)",g_Heal[Npc])
		menu_additem(Menu,Line,"3")
	}
	else if(!Doc && g_RobProfile[Npc][0])
		menu_additem(Menu,"* Rob","3")
	if(Doc)
		CureRow(id,Menu,"4")

	arpvgui_menu_display(id,Menu,"arpnpc.front",Title,"ShopFrontHandle")
}

public ShopFrontHandle(id,Menu,Item)
{
	// H9: the cure of an addiction is the row whose info is 4
	new Cure
	if(Item != MENU_EXIT)
	{
		new Access,Info[4],Name[2],Callback
		menu_item_getinfo(Menu,Item,Access,Info,3,Name,1,Callback)
		Cure = equal(Info,"4")
	}

	menu_destroy(Menu)

	if(Item == MENU_EXIT || !ARP_NpcDistance(id,g_CurNpcId[id]))
		return

	if(Cure)
		DoctorCure(id)
	else if(Item == 1)
		SellMenu(id)
	else if(Item == 0)
		g_FrontDoc[id] ? Doctor(id,g_CurNpcId[id]) : Edeka(id,g_CurNpcId[id])
	else if(g_FrontDoc[id])
		DoctorHeal(id)
	else
		ShopRob(id)
}

ShopRob(id)
{
	new Data[34]
	Data[0] = id
	copy(Data[1],32,g_RobProfile[g_CurNpc[id]])

	ARP_CallEvent("Rob_Begin",Data,34)
}

// the entry that leads to the list: how many of the things the player carries are bought here
SellTitle(id,Out[],Len)
{
	new Rest,Rows = SellFill(id,-1,false,Rest)
	if(Rows)
		format(Out,Len,"Sell (%d)",Rows)
	else
		copy(Out,Len,"Sell (nothing of yours)")
}

// H9: only what the player carries and this salesman buys (the Mineral Trader's ores and crystals among them): what he buys and the
// player has none of is not listed (All stays for the old "all" row's handler). A player who has nothing for him is told so
SellMenu(id,bool:All = false)
{
	new Rest,Title[40]
	TaxTitle(id,"ARP Sell",Title,39)
	new Menu = menu_create(Title,"SellMenuHandle"),Rows = SellFill(id,Menu,All,Rest)

	if(Rows)
		arpvgui_menu_display(id,Menu,"arpnpc.sell",Title,"SellMenuHandle")
	else
	{
		menu_destroy(Menu)
		client_print(id,print_chat,Rest ? "[ARP] You carry nothing that is bought here." : "[ARP] Nothing is bought here right now.")
	}
}

// Puts the rows of a list into Menu and returns their number; with Menu -1 it only counts, with -2 they go to the shop window (ShopOffer). Rest: how many things he buys that the player has none of
SellFill(id,Menu,bool:All,&Rest)
{
	new Npc = g_CurNpc[id],Name[33],Line[64],Info[16],Mark[10],Rows,For[32]

	Rest = 0
	for(new Gear = 1;!All && ARP_ValidItemId(Gear);Gear++)
	{
		new Float:Worth,As = ARP_GetUserItemNum(id,Gear) > 0 ? mkt_gear(Gear,Worth) : 0
		new Row = As ? mkt_row(Npc,As) : -1
		if(Row < 0 || !ArrayGetCell(g_Mkt,Row,M_PAY))
			continue

		new Pay = floatround(mkt_pay(Npc,As,1) * Worth + 0.01,floatround_floor)
		if(Pay < 1)
			continue

		Rows++
		if(Menu == -2)
			ShopOffer(id,Row,Gear,Gear,ARP_GetUserItemNum(id,Gear),Pay,mkt_level(Npc,As),mkt_bench(Gear) ? 32 : Worth < 1.0 ? 16 : 0)
		if(Menu < 0)
			continue

		ARP_GetItemName(Gear,Name,32)
		mkt_mark(Npc,As,Mark,9)
		TaxSellText(id,For,31,Pay)
		if(mkt_bench(Gear))
			format(Line,63,"%.22s (bench-made) - %s%s",Name,For,Mark)
		else if(Worth < 1.0)
			format(Line,63,"%.22s (worn) - %s%s",Name,For,Mark)
		else
			format(Line,63,"%.22s (1) - %s%s",Name,For,Mark)
		format(Info,15,"%d %d",Row,Gear)
		menu_additem(Menu,Line,Info)
	}
	for(new Pass;Pass < 2;Pass++)
	{
		// whoever buys anything: the rest of what the player has, before what he has none of
		new Any = Pass && !All ? mkt_row(Npc,0) : -1
		for(new Other = 1;Any >= 0 && ARP_ValidItemId(Other);Other++)
		{
			new Have = ARP_GetUserItemNum(id,Other),Float:Worth
			if(Have < 1 || !any_takes(Npc,Other))
				continue

			new As = mkt_gear(Other,Worth),Own = mkt_row(Npc,As ? As : Other)
			if(Own >= 0 && ArrayGetCell(g_Mkt,Own,M_PAY))
				continue

			Rows++
			if(Menu == -2)
				ShopOffer(id,Any,Other,Other,Have,any_pay(Npc,Other,1),mkt_level(Npc,0),0)
			if(Menu < 0)
				continue

			ARP_GetItemName(Other,Name,32)
			mkt_mark(Npc,0,Mark,9)
			TaxSellText(id,For,31,any_pay(Npc,Other,1))
			format(Line,63,"%.22s (%d) - %s%s",Name,Have,For,Mark)
			format(Info,15,"%d %d",Any,Other)
			menu_additem(Menu,Line,Info)
		}
		for(new i,Num = ArraySize(g_Mkt);i < Num;i++)
		{
			if(ArrayGetCell(g_Mkt,i,M_NPC) != Npc || !ArrayGetCell(g_Mkt,i,M_PAY))
				continue

			new Item = ArrayGetCell(g_Mkt,i,M_ITEM),Have = ARP_GetUserItemNum(id,Item),Pay = mkt_pay(Npc,Item,1)
			if((Have > 0) != (Pass == 0) || Pay < 1)
				continue
			if(Pass)
				Rest++
			if(All != (Pass == 1))
				continue

			Rows++
			if(Menu == -2)
				ShopOffer(id,i,0,Item,Have,Pay,mkt_level(Npc,Item),0)
			if(Menu < 0)
				continue

			ARP_GetItemName(Item,Name,32)
			mkt_mark(Npc,Item,Mark,9)
			TaxSellText(id,For,31,Pay)
			if(Have > 0)
				format(Line,63,"%.22s (%d) - %s%s",Name,Have,For,Mark)
			else
				format(Line,63,"%s - %s%s",Name,For,Mark)
			num_to_str(i,Info,15)
			menu_additem(Menu,Line,Info)
		}
	}

	return Rows
}

public SellMenuHandle(id,Menu,Item)
{
	new Access,Info[16],Name[4],Callback,Row[8],Gear[8]
	if(Item >= 0)
		menu_item_getinfo(Menu,Item,Access,Info,15,Name,3,Callback)
	menu_destroy(Menu)

	if(Item < 0 || !ARP_NpcDistance(id,g_CurNpcId[id]))
		return

	if(equal(Info,"all"))
	{
		SellMenu(id,true)
		return
	}

	parse(Info,Row,7,Gear,7)
	g_SellRow[id] = str_to_num(Row)
	g_SellGear[id] = str_to_num(Gear)
	SellAmount(id)
}

// what is sold in a row: its own item, or the adventure weapon that was picked; 0: that one is no longer what it was
SellItem(id,Row,&Float:Worth)
{
	new Item = ArrayGetCell(g_Mkt,Row,M_ITEM)
	Worth = 1.0
	if(!Item)
		return any_takes(ArrayGetCell(g_Mkt,Row,M_NPC),g_SellGear[id]) ? g_SellGear[id] : 0
	if(!g_SellGear[id])
		return Item

	return ARP_ValidItemId(g_SellGear[id]) && mkt_gear(g_SellGear[id],Worth) == Item ? g_SellGear[id] : 0
}

SellPay(Row,Item,Num,Float:Worth)
{
	new Npc = ArrayGetCell(g_Mkt,Row,M_NPC),As = ArrayGetCell(g_Mkt,Row,M_ITEM)

	return As ? floatround(mkt_pay(Npc,As,Num) * Worth + 0.01,floatround_floor) : any_pay(Npc,Item,Num)
}

SellAmount(id)
{
	new Row = g_SellRow[id],Npc = g_CurNpc[id]
	if(Row < 0 || Row >= ArraySize(g_Mkt) || ArrayGetCell(g_Mkt,Row,M_NPC) != Npc || !get_pcvar_num(p_ShopBuy))
		return

	new Float:Worth,Item = SellItem(id,Row,Worth),Have = Item ? min(ARP_GetUserItemNum(id,Item),SELL_MOST) : 0,Name[33],Line[64]
	if(!Item)
	{
		SellMenu(id)
		return
	}
	ARP_GetItemName(Item,Name,32)
	if(Have < 1)
	{
		client_print(id,print_chat,"[ARP] You have no %s.",Name)
		SellMenu(id)
		return
	}

	new Title[40]
	format(Title,39,"Sell %s",Name)
	new Menu = menu_create(Title,"SellAmountHandle")
	g_SellNum[id][0] = 1
	g_SellNum[id][1] = Have > 5 ? 5 : Have
	g_SellNum[id][2] = Have
	for(new i;i < 3;i++)
	{
		if(i && g_SellNum[id][i] == g_SellNum[id][i - 1])
			break
		g_SellFor[id][i] = SellPay(Row,Item,g_SellNum[id][i],Worth)
		new For[32]
		TaxSellText(id,For,31,g_SellFor[id][i])
		format(Line,63,"%s%d - %s",g_SellNum[id][i] == Have && Have > 1 ? "All " : "",g_SellNum[id][i],For)
		menu_additem(Menu,Line,"")
	}

	arpvgui_menu_display(id,Menu,"arpnpc.sellnum",Title,"SellAmountHandle")
}

public SellAmountHandle(id,Menu,Pick)
{
	menu_destroy(Menu)

	if(Pick < 0 || Pick > 2 || !ARP_NpcDistance(id,g_CurNpcId[id]) || !is_user_alive(id))
		return

	new Row = g_SellRow[id],Npc = g_CurNpc[id],Num = g_SellNum[id][Pick]
	if(Row < 0 || Row >= ArraySize(g_Mkt) || ArrayGetCell(g_Mkt,Row,M_NPC) != Npc || !get_pcvar_num(p_ShopBuy))
		return

	new Total,Tax,Name[33]
	switch(SellDo(id,Num,g_SellFor[id][Pick],Total,Tax,Name))
	{
		case SELL_OK :
		{
			SellSaid(id,Num,Name,Total,Tax)
			SellMenu(id)
		}
		case SELL_FEW :
		{
			client_print(id,print_chat,"[ARP] You do not have that many any more.")
			SellAmount(id)
		}
		case SELL_CHEAP :
		{
			client_print(id,print_chat,"[ARP] The price has just changed.")
			SellAmount(id)
		}
		default :
			client_print(id,print_chat,"[ARP] This cannot be sold right now.")
	}
}

// ---- H9: salesmen who do not stay in one place ------------------------------------------------------------------------------------------------------
// arp_h9_npcmove: the seconds a salesman with  spot "x y z"  lines in his npcs.ini block stays in one of these places, a little more or less each time. He goes
// while nobody sees him go or come. 0: he stands where his block's origin is.

// a line  spot "x y z"  of npcs.ini; false: it is another line
bool:move_line(const Line[])
{
	new Text[128],Word[8],At[3][12],Row[PLACE]
	copy(Text,127,Line)
	trim(Text)
	if(!equali(Text,"spot",4) || (Text[4] != ' ' && Text[4] != '^t'))
		return false

	parse(Text,Word,7,Text,127)
	remove_quotes(Text)
	parse(Text,At[0],11,At[1],11,At[2],11)
	Row[P_NPC] = g_NpcNum
	for(new i;i < 3;i++)
		Row[P_AT][i] = _:str_to_float(At[i])
	ArrayPushArray(g_Places,Row)

	return true
}

// somebody is near the place or sees it
bool:move_seen(const Float:At[3],Float:Near,Float:Sight)
{
	new Players[MAX_PLAYERS],Num,Float:Eyes[3],Float:Ofs[3],Float:End[3]
	get_players(Players,Num,"ach")
	for(new i;i < Num;i++)
	{
		entity_get_vector(Players[i],EV_VEC_origin,Eyes)
		new Float:Far = vector_distance(Eyes,At)
		if(Far <= Near)
			return true
		if(Far > Sight)
			continue

		entity_get_vector(Players[i],EV_VEC_view_ofs,Ofs)
		for(new k;k < 3;k++)
			Eyes[k] += Ofs[k]
		trace_line(Players[i],Eyes,At,End)
		if(vector_distance(End,At) < 40.0)
			return true
	}

	return false
}

// He looks to where there is most room
Float:move_yaw(Ent,const Float:At[3])
{
	new Float:End[3],Float:To[3],Float:Best,Float:Yaw
	for(new Float:Try = 0.0;Try < 360.0;Try += 45.0)
	{
		To[0] = At[0] + 1024.0 * floatcos(Try,degrees)
		To[1] = At[1] + 1024.0 * floatsin(Try,degrees)
		To[2] = At[2]
		trace_line(Ent,At,To,End)
		new Float:Far = vector_distance(At,End)
		if(Far > Best)
		{
			Best = Far
			Yaw = Try
		}
	}

	return Yaw
}

bool:move_npc(Npc)
{
	new Row[PLACE],Float:At[3],Float:Angles[3],Ent = g_NpcId[Npc],Num = ArraySize(g_Places),First = random(max(Num,1))
	for(new i;i < Num;i++)
	{
		new Index = (First + i) % Num
		ArrayGetArray(g_Places,Index,Row)
		if(Row[P_NPC] != Npc || Index == g_PlaceNow[Npc])
			continue

		for(new k;k < 3;k++)
			At[k] = Float:Row[P_AT][k]
		At[2] += 2.0
		if(trace_hull(At,HULL_HUMAN,Ent) || move_seen(At,MOVE_NEAR,MOVE_SIGHT))
			continue

		Angles[1] = move_yaw(Ent,At)
		entity_set_origin(Ent,At)
		entity_set_vector(Ent,EV_VEC_angles,Angles)
		drop_to_floor(Ent)
		g_PlaceNow[Npc] = Index

		return true
	}

	return false
}

bool:move_has(Npc)
{
	for(new i,Num = ArraySize(g_Places);i < Num;i++)
		if(ArrayGetCell(g_Places,i,P_NPC) == Npc)
			return true

	return false
}

public MoveTick()
{
	new Every = get_pcvar_num(p_Move),Now = get_systime(),Float:At[3]
	if(Every < 1 || !g_Places || !ArraySize(g_Places))
		return

	for(new Npc;Npc < g_NpcNum;Npc++)
	{
		if(Now < g_MoveAt[Npc] || !is_valid_ent(g_NpcId[Npc]) || !move_has(Npc))
			continue

		new bool:Late = g_MoveAt[Npc] && Now > g_MoveAt[Npc] + MOVE_OVERDUE
		entity_get_vector(g_NpcId[Npc],EV_VEC_origin,At)
		if(move_seen(At,Late ? MOVE_TRADE : MOVE_NEAR,Late ? 0.0 : MOVE_SIGHT) || !move_npc(Npc))
			continue

		g_MoveAt[Npc] = Now + Every * random_num(70,130) / 100
	}
}

// the server's console: where they are, and when they go
public CmdMoveShow()
{
	new Name[33],Float:At[3],Every = get_pcvar_num(p_Move)
	server_print("salesmen who move: %s, every %d seconds",Every > 0 ? "on" : "off",Every)
	for(new Npc;Npc < g_NpcNum;Npc++)
		if(is_valid_ent(g_NpcId[Npc]) && move_has(Npc))
		{
			entity_get_string(g_NpcId[Npc],EV_SZ_noise1,Name,32)
			entity_get_vector(g_NpcId[Npc],EV_VEC_origin,At)
			server_print("  %s at %.0f %.0f %.0f, place %d, goes in %d s",Name,At[0],At[1],At[2],g_PlaceNow[Npc],max(0,g_MoveAt[Npc] - get_systime()))
		}

	return PLUGIN_HANDLED
}

public CmdMoveNow()
{
	for(new Npc;Npc < g_NpcNum;Npc++)
		if(is_valid_ent(g_NpcId[Npc]) && move_has(Npc))
			move_npc(Npc)

	return CmdMoveShow()
}

FindNpc(Ent)
{
	for(new Count;Count < 50;Count++)
		if(Ent == g_NpcId[Count])
			return Count
		
	return FAILED
}

// TS ammo: TSX's native ts_setuserammo (tsfun.inc), which H9's AMX Mod X provides for TS 3.0 and
// reTS alike, in place of the TS 3.0 private-data writer that stood here.

// H9: the item a shop line of npcs.ini names: the shortest whose name holds it at the start of a word (no letter or digit before it), so "Rope" is never "Pyrope Crystal"
// (ARP_FindItemId alone takes it anywhere in a name: with arp_h9_restraints 0 there is no Rope, and the Black Market sold the crystal instead)
H9_ShopItem(Want[])
{
	new Found[16],Num = ARP_FindItemId(Want,Found,sizeof Found),Name[33],At
	for(new i;i < Num && i < sizeof Found;i++)
	{
		ARP_GetItemName(Found[i],Name,charsmax(Name))
		At = containi(Name,Want)
		if(At == 0 || (At > 0 && !isalnum(Name[At - 1])))
			return Found[i]
	}
	return 0
}
