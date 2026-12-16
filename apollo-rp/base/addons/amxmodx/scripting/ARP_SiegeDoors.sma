#include <amxmodx>
#include <engine>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Siege>
#include <ApolloRP_Zone>

// H9: ARP_SiegeDoors -- who may pass the doors of a town's cop properties while the town is in siege and once another faction holds it, the words that follow the holder (the plaque, the
// two Xenon clerks, a "Held by:" line on the HUD), the doors a siege left open and the Proletarian claimant's right to hire (docs\ARP_SIEGE.txt).
//
// THE QUESTIONS IT ANSWERS. ARP_Core asks ARP_H9_DoorAsk at a door's pass test and when it builds a plaque, ARP_Commands asks ARP_H9_JobRight at arp_employ and arp_fire after its own test
// said no (include\ApolloRP_H9Siege.inc). Both answers come from memory. The plugin keeps no state in the cores, writes nothing to a character (a claimant's standing is worked out each time:
// his team must be the holder's faction) and never fires an entity of the map but a door in the close-up pass. The holder, the claimant and the siege of a town are ARP_Siege's; they are
// kept here from its two forwards and read again every second.
//
// A COP PROPERTY is a row of the property table that is state property (price 0, no owner), locked, and sealed to a cop letter (arp_police_access, arp_h9_insurgent_access, arp_h9_cops_pro) or
// to a head letter (siege.ini's head of a faction: g, n). The table of its doors is built from the map's func_door and func_door_rotating entities that the core binds to a property
// (ARP_PropertyMatch) and is read again, for the property side, every second: an arp_setproperty is followed within a second. A door has one of four classes: OPEN (a door of a cop property that a
// siege opens), SHUT (one that follows the holder but that a siege keeps shut: a `shut` line of siege.ini), LEAD (a door of a leadership room: a head letter and no cop letter; it opens to the
// holder's head and to a Proletarian claimant, never to the public) and NEVER (a `never` line: not governed at all).
//
// THE DECISION (what 1 of ARP_H9_DoorAsk), in this order: no answer for a door of no class; arp_h9_siege_doors and an OPEN door of a town in siege (every town, with arp_h9_siege_doors_scope 1)
// answer 2, the property stands open to everyone; arp_h9_holder_doors 0 ends here; the claimant of the town, while his team is the holder's faction, passes every door of the town but a leadership
// room (a Proletarian claimant leads, so that room too); the holder's cop letters (head letters for a leadership room) pass; under any holder but the Ministry whoever else asks is told 3, his
// letters do not open it (the rows' letters are the Ministry's and are void there). Under the Ministry the answer is 0 wherever the stock test passes him, and 1 for a member of the Ministry's
// Medical Division (the medical letter) at every door but a leadership room's. The ask reads arrays and a few natives (ARP_H9_SideOf, ARP_H9_FactionOf, ARP_GetUserAccess).
// A player's side is ARP_H9_SideOf's while team play runs; without it (the core answers 0 for everyone) the same rule is made here from his job's letters and his faction
// (sd_side), so that a town a player-made faction holds still opens to its members and claimant, and the Medical Division still passes.
//
// THE WORDS (what 2, 3 and 4), behind arp_h9_holder_names and only while a faction other than the Ministry holds the town: the heading of the properties of siege.ini's [names], the
// "Affiliation:" word of every cop property and the "Restricted:" word (a door's, or the head's for a leadership room). The two Xenon clerks' names (the [names] npc rows) follow the holder and
// are put back by the Ministry, by arp_h9_holder_names 0, by ARP_Error and at the end of the map. arp_h9_holder_hud adds "Held by: <name>" (and " (sieged)") to the Location line's HUD.
//
// THE RECRUITERS (arp_h9_holder_recruit): the NPCs of a [names] npc row marked by a `recruiter` line are a town's recruiting office. Under a holder other than the Ministry the office wears
// the model of the holder's [faction] `recruit` line and offers its job (ARP_NPCs asks SD_RecruitJob when someone uses it); a faction with no job there (the Proletarians: their claimant
// hires) and a player-made faction offer none and say who does. A model is put on only when another NPC of the map already wears it (so it is precached); else the office keeps its own.
//
// THE CLOSE-UP PASS (arp_h9_siege_doors_close). A toggle door that someone opened during a siege stays open when it ends. When a siege ends, every OPEN door of that town that stands open at rest
// is used once (force_use, the call the core makes for a use key), at once and again 3 s and 6 s later; a door still moving, or with a living player near it, is left to the next run. With
// arp_h9_siege_doors_scope 1 the pass covers every town when the last siege ends.
//
// SWITCHES. Every cvar is 0 (stock) until arp.cfg sets it, is read by the plugin's own once-a-second task and leaves nothing behind when it is 0: no word answered, the clerks' names put back,
// no HUD line, no pass. arp_h9_cops_pro (default o) is data, the letters of the Proletarian cop jobs.
//
// A missing ARP_Siege (a native of it is called and not there) is one log line and an idle plugin that answers 0 to everything.

#pragma dynamic 8192

#define SD_TOWNS        8        // towns of ARP_Siege that the plugin follows
#define SD_PROPS        1024     // properties the tables hold
#define SD_ENTS         4096     // entity indexes the table of doors covers
#define SD_LIST         32       // lines of siege.ini's [doors]
#define SD_ROWS         32       // property rows of siege.ini's [names]
#define SD_NPCROWS      8        // npc rows of siege.ini's [names]
#define SD_NPCS         16       // NPC entities that follow a holder
#define SD_ZONES        8        // zone boxes read from zones.ini
#define SD_CELL         33       // a name of the table: 32 characters and the end
#define SD_LINE         256      // the characters of a line of siege.ini that are read (as ARP_Siege reads them): a longer line is ignored
#define SD_BEAT         1.0
#define SD_TASK_BEAT    7931
#define SD_TASK_PASS    7940     // the close-up pass of a town: this plus the town's slot times 4 plus its step
#define SD_PASS_GAP     3.0      // seconds between two runs of the pass
#define SD_PASS_MARGIN  32.0     // units around a door within which a living player keeps it open
#define SD_REPORT_BEATS 3        // beats after the tables are built before the names that match nothing are said
#define SD_NPC_EVERY    5        // beats between two looks for the NPCs of the names table

// the sections of siege.ini
#define SD_S_NONE       0
#define SD_S_TOWN       1
#define SD_S_FACTION    2
#define SD_S_DOORS      3
#define SD_S_NAMES      4

// what a door is
#define SD_C_NONE       0
#define SD_C_OPEN       1
#define SD_C_SHUT       2
#define SD_C_LEAD       3
#define SD_C_NEVER      4

// what a property is
#define SD_K_NONE       0
#define SD_K_COP        1
#define SD_K_LEAD       2

// what a name of [doors] says
#define SD_F_SHUT       1
#define SD_F_NEVER      2
#define SD_F_AUTO       4

// registered by ARP_Core, which no include declares
native ARP_PropertyNum()
native ARP_DoorNum()

new p_Siege
new p_Scope
new p_Close
new p_Holder
new p_Names
new p_Hud
new p_Hire
new p_CopsPro
new p_Recruit

// the switches as the last beat read them: the ask reads these, never the cvars
new g_CvSiege
new g_CvScope
new g_CvClose
new g_CvHolder
new g_CvNames
new g_CvHud
new g_CvHire
new g_CvRecruit
new g_CvAny

// the letters: the cop letters of each faction (1 Middle Sea Republic, 2 Insurrection, 3 Proletarians), all three together, and the head letters
new g_CopMask[ARP_H9_HOLDER_PRO + 1]
new g_CopAll
new g_GMask	// the Lord Minister's letter g: the Ministry's side, as the core counts it
new g_MedMask	// the medical letter (arp_medical_access): the Medical Division's ranks are the Ministry's as much as its police
new g_HeadMask[ARP_H9_HOLDER_PRO + 1]
new g_HeadAll

// siege.ini: the factions' words, the zones of the towns, the doors a siege keeps shut or leaves alone, the names that follow a holder
new g_FacName[ARP_H9_HOLDER_PRO + 1][SD_CELL]
new g_FacAff[ARP_H9_HOLDER_PRO + 1][SD_CELL]
new g_FacWho[ARP_H9_HOLDER_PRO + 1][SD_CELL]
new g_FacHeadWho[ARP_H9_HOLDER_PRO + 1][SD_CELL]
new g_FacRecJob[ARP_H9_HOLDER_PRO + 1][33]
new g_FacRecModel[ARP_H9_HOLDER_PRO + 1][65]
new g_IniTownKey[SD_TOWNS][8]
new g_IniTownZone[SD_TOWNS][SD_CELL]
new g_IniTowns
new g_ListName[SD_LIST][65]
new g_ListKind[SD_LIST]
new g_ListHit[SD_LIST]
new g_ListNum
new g_RowProp[SD_ROWS][65]
new g_RowCell[SD_ROWS][3][SD_CELL]
new g_RowHit[SD_ROWS]
new g_RowIdx[SD_ROWS]
new g_RowNum
new g_NpcRowName[SD_NPCROWS][SD_CELL]
new g_NpcRowCell[SD_NPCROWS][3][SD_CELL]
new g_NpcRowHit[SD_NPCROWS]
new g_NpcRowRecruit[SD_NPCROWS]
new g_NpcRowNum
new g_IniLines

// zones.ini: the boxes of the towns
new g_ZoneName[SD_ZONES][SD_CELL]
new Float:g_ZoneMin[SD_ZONES][3]
new Float:g_ZoneMax[SD_ZONES][3]
new g_Zones

// the towns of ARP_Siege and what the plugin knows of each
new g_Towns
new g_TownKey[SD_TOWNS][8]
new g_TownZone[SD_TOWNS][SD_CELL]
new g_TownBox[SD_TOWNS]
new g_Holder[SD_TOWNS]
new g_Siege[SD_TOWNS]
new g_Claim[SD_TOWNS]
new g_SiegeAny
new g_Here[MAX_PLAYERS + 1]

// the properties and the doors
new g_DoorProp[SD_ENTS]
new g_DoorFlag[SD_ENTS]
new g_DoorTurns[SD_ENTS]
new g_DoorAuto[SD_ENTS]	// 1: the auto-close may shut it (a door of a town's state property, or named by autoclose in [doors])
new Float:g_DoorShut[SD_ENTS][3]	// a rotating door's angles shut, as the map made it (the auto-close tells it open by them)
new Float:g_DoorOpenAt[SD_ENTS]	// since when it stands open at rest, 0: it does not (the auto-close)
new p_AutoClose
new g_PropKind[SD_PROPS + 1]
new g_PropTown[SD_PROPS + 1]
new g_PropFlag[SD_PROPS + 1]
new g_PropRow[SD_PROPS + 1]
new g_PropN
new g_DoorN
new g_Built
new g_BuiltBeats
new g_Reported
new g_LogCops[SD_TOWNS + 1]
new g_LogDoors[5]
new g_LogDone

// the NPCs that follow a holder
new g_NpcEnt[SD_NPCS]
new g_NpcRow[SD_NPCS]
new g_NpcOrig[SD_NPCS][SD_CELL]
new g_NpcTown[SD_NPCS]
new g_NpcCur[SD_NPCS]
new g_NpcModel[SD_NPCS][65]
new g_Npcs
new g_NpcBeat

new g_Init
new g_NoSiege
new g_NoZone
new g_NoSiegeSaid

// ---------------------------------------------------------------------------------------------------------------------- start

public plugin_natives()
{
	set_native_filter("sd_NativeFilter")
	set_module_filter("sd_ModuleFilter")
}

// The plugin loads without ARP_Siege and without ARP_Zones: a native of either that is not there is noted when the plugin loads, and answers 0 when it is called. Without ARP_Siege the
// plugin says so once in the log and does nothing.
public sd_NativeFilter(const name[],index,trap)
{
	#pragma unused index

	if(equal(name,"ARP_H9_Siege",12) || equal(name,"ARP_H9_Town",11))
	{
		g_NoSiege = 1

		if(trap)
			sd_say_nosiege()

		return PLUGIN_HANDLED
	}

	if(equal(name,"ARP_GetUserZone"))
	{
		g_NoZone = 1

		return PLUGIN_HANDLED
	}

	return trap ? PLUGIN_CONTINUE : PLUGIN_HANDLED
}

sd_say_nosiege()
{
	if(g_NoSiegeSaid)
		return

	g_NoSiegeSaid = 1
	log_amx("[SIEGE] ARP_Siege is not loaded: ARP_SiegeDoors idles")
}

public sd_ModuleFilter(const library[])
{
	if(equali(library,"arp_zone"))
		return PLUGIN_HANDLED

	return PLUGIN_CONTINUE
}

public plugin_init()
{
	// 0 is stock Apollo RP for each of these. arp_h9_siege_doors: a siege opens the open doors of its town to everyone; arp_h9_siege_doors_scope 1: of every town while any siege runs;
	// arp_h9_siege_doors_close: when a siege ends the doors it left open are shut; arp_h9_holder_doors: the doors follow the holder of the town; arp_h9_holder_names: the plaque and the two
	// clerks name the holder; arp_h9_holder_hud: the "Held by:" line; arp_h9_holder_hire: the claimant of a town the Proletarians hold hires their cop jobs. arp_h9_cops_pro: the letters
	// of those jobs. arp_h9_holder_recruit: a town's recruiting offices recruit for its holder
	p_Siege = register_cvar("arp_h9_siege_doors","0")
	p_Scope = register_cvar("arp_h9_siege_doors_scope","0")
	p_Close = register_cvar("arp_h9_siege_doors_close","0")
	// arp_h9_doors_autoclose: the doors of the towns' state property (the buildings a siege claims: every cop property, the Lord Minister's rooms too) and the doors
	// siege.ini names with autoclose in [doors] shut that many seconds after they came to rest open, unless a living player stands in them. Every other door
	// (houses, shops, the map's own) keeps the map's behaviour. 0: none is shut (stock)
	p_AutoClose = register_cvar("arp_h9_doors_autoclose","0")
	set_task(1.0,"sd_AutoClose",SD_TASK_BEAT + 1,_,_,"b")
	p_Holder = register_cvar("arp_h9_holder_doors","0")
	p_Names = register_cvar("arp_h9_holder_names","0")
	p_Hud = register_cvar("arp_h9_holder_hud","0")
	p_Hire = register_cvar("arp_h9_holder_hire","0")
	p_CopsPro = register_cvar("arp_h9_cops_pro","o")
	p_Recruit = register_cvar("arp_h9_holder_recruit","0")

	set_task(SD_BEAT,"sd_Beat",SD_TASK_BEAT,_,_,"b")
}

public ARP_Init()
{
	ARP_RegisterPlugin("SiegeDoors",ARP_VERSION,"H9","Answers who may pass a town's cop doors in a siege and under each holder, names the holder on plaques and the HUD, and lets the claimant of a Proletarian town hire")

	ARP_RegisterEvent("HUD_Render","sd_EventHud")

	sd_ini_load()
	sd_zones_load()

	if(g_NoSiege)
		sd_say_nosiege()

	g_Init = 1
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	sd_npc_restore()

	pause("d")
}

public plugin_end()
	sd_npc_restore()

public client_putinserver(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Here[id] = 1
}

public client_disconnected(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	g_Here[id] = 0

	for(new t;t < g_Towns;t++)
		if(g_Claim[t] == id)
			g_Claim[t] = 0
}

// ---------------------------------------------------------------------------------------------------------------------- siege.ini

// A value is a bare word or a "quoted string" (parse reads both). Every cell of the names table is 32 characters or fewer.
stock sd_cut(Dest[],const Src[],const What[])
{
	if(strlen(Src) > SD_CELL - 1)
		log_amx("[SIEGE] siege.ini: %s is longer than %d characters and is cut",What,SD_CELL - 1)

	copy(Dest,SD_CELL - 1,Src)

	// no "%" reaches a client: TS's client reads a centre print's text as a printf format
	new i,j

	for(i = 0;Dest[i];i++)
		if(Dest[i] != '%')
			Dest[j++] = Dest[i]

	Dest[j] = 0
}

stock sd_fac_of(const Key[])
{
	if(equali(Key,"msr"))
		return ARP_H9_HOLDER_MSR

	if(equali(Key,"ins"))
		return ARP_H9_HOLDER_INS

	if(equali(Key,"pro"))
		return ARP_H9_HOLDER_PRO

	return 0
}

stock sd_ini_town(const Key[])
{
	for(new i;i < g_IniTowns;i++)
		if(equali(g_IniTownKey[i],Key))
			return i

	if(g_IniTowns >= SD_TOWNS)
		return -1

	copy(g_IniTownKey[g_IniTowns],7,Key)

	return g_IniTowns++
}

// the sections and keys of this plugin; the others are read by ARP_Siege and ARP_SiegeClaim and are left alone
sd_ini_load()
{
	new File = ARP_FileOpen("siege.ini","r")
	if(!File)
	{
		log_amx("[SIEGE] siege.ini: no file for this map, so ARP_SiegeDoors has no names and no zones")

		return
	}

	new Line[SD_LINE],Key[32],V1[72],V2[40],V3[40],V4[40],Kind[16],SectKey[16]
	new Sect = SD_S_NONE,Town = -1,Fac,Num,Len,LineNo,c

	while(!feof(File))
	{
		Line[0] = 0
		fgets(File,Line,SD_LINE - 1)
		Len = strlen(Line)
		LineNo++

		// a line longer than that is ignored (fgets keeps the start of a line and drops the rest of it, so the next read is the next line): a comment whatever its length and
		// without a word, any other line with one log line
		if(Len >= SD_LINE - 2 && Line[Len - 1] != '^n')
		{
			for(c = 0;Line[c] == ' ' || Line[c] == '^t';)
				c++

			if(Line[c] != ';')
				log_amx("[SIEGE] siege.ini: line %d is longer than %d characters and is ignored",LineNo,SD_LINE - 2)

			continue
		}

		trim(Line)
		if(!Line[0] || Line[0] == ';')
			continue

		if(Line[0] == '[')
		{
			Sect = SD_S_NONE
			Town = -1
			Fac = 0

			new End = contain(Line,"]")
			if(End < 2)
				continue

			Line[End] = 0
			Kind[0] = 0
			SectKey[0] = 0
			parse(Line[1],Kind,15,SectKey,15)

			if(equali(Kind,"town"))
			{
				Sect = SD_S_TOWN
				Town = SectKey[0] ? sd_ini_town(SectKey) : -1
			}
			else if(equali(Kind,"faction"))
			{
				Fac = sd_fac_of(SectKey)
				if(Fac)
					Sect = SD_S_FACTION
				else
					log_amx("[SIEGE] siege.ini: [faction %s] is none of msr, ins and pro and is ignored",SectKey)
			}
			else if(equali(Kind,"doors"))
				Sect = SD_S_DOORS
			else if(equali(Kind,"names"))
				Sect = SD_S_NAMES

			continue
		}

		if(Sect == SD_S_NONE)
			continue

		Key[0] = 0
		V1[0] = 0
		V2[0] = 0
		V3[0] = 0
		V4[0] = 0
		Num = parse(Line,Key,31,V1,71,V2,39,V3,39,V4,39) - 1
		g_IniLines++

		switch(Sect)
		{
			case SD_S_TOWN:
			{
				if(equali(Key,"zone"))
				{
					if(Num < 1)
						log_amx("[SIEGE] siege.ini: zone of [town %s] has no value and is ignored",SectKey)
					else if(Town >= 0)
						sd_cut(g_IniTownZone[Town],V1,"a zone name")
				}
				else if(!equali(Key,"name") && !equali(Key,"prefix") && !equali(Key,"property") && !equali(Key,"claim") && !equali(Key,"terminal") && !equali(Key,"treasury"))
					log_amx("[SIEGE] siege.ini: unknown key '%s' in [town %s] is ignored",Key,SectKey)
			}
			case SD_S_FACTION:
			{
				if(equali(Key,"head"))
				{
					// "" is no head letter
					new Letters[JOB_ACCESSES + 1]
					copy(Letters,JOB_ACCESSES,V1)
					g_HeadMask[Fac] = ARP_AccessToInt(Letters)
				}
				else if(equali(Key,"name") || equali(Key,"affiliation") || equali(Key,"who") || equali(Key,"headwho"))
				{
					if(Num < 1)
						log_amx("[SIEGE] siege.ini: %s of [faction %s] has no value and is ignored",Key,SectKey)
					else if(equali(Key,"name"))
						sd_cut(g_FacName[Fac],V1,"a faction's name")
					else if(equali(Key,"affiliation"))
						sd_cut(g_FacAff[Fac],V1,"an affiliation")
					else if(equali(Key,"who"))
						sd_cut(g_FacWho[Fac],V1,"a who")
					else
						sd_cut(g_FacHeadWho[Fac],V1,"a headwho")
				}
				else if(equali(Key,"recruit"))
				{
					// recruit "<model>" "<job>": "" is no model (the office keeps its own), no job or "" (the office hires nobody under this holder)
					copy(g_FacRecModel[Fac],64,V1)
					copy(g_FacRecJob[Fac],32,Num >= 2 ? V2 : "")
				}
				else if(!equali(Key,"full"))
					log_amx("[SIEGE] siege.ini: unknown key '%s' in [faction %s] is ignored",Key,SectKey)
			}
			case SD_S_DOORS:
			{
				if(equali(Key,"shut") || equali(Key,"never") || equali(Key,"autoclose"))
				{
					if(Num < 1)
						log_amx("[SIEGE] siege.ini: %s in [doors] has no value and is ignored",Key)
					else if(g_ListNum < SD_LIST)
					{
						copy(g_ListName[g_ListNum],64,V1)
						g_ListKind[g_ListNum] = equali(Key,"never") ? SD_F_NEVER : (equali(Key,"autoclose") ? SD_F_AUTO : SD_F_SHUT)
						g_ListNum++
					}
					else
						log_amx("[SIEGE] siege.ini: [doors] holds %d lines at most, '%s' is ignored",SD_LIST,V1)
				}
				else
					log_amx("[SIEGE] siege.ini: unknown key '%s' in [doors] is ignored",Key)
			}
			case SD_S_NAMES:
			{
				if(equali(Key,"property") || equali(Key,"npc"))
				{
					if(Num < 4)
						log_amx("[SIEGE] siege.ini: %s in [names] has too few values and is ignored",Key)
					else if(equali(Key,"property"))
					{
						if(g_RowNum < SD_ROWS)
						{
							copy(g_RowProp[g_RowNum],64,V1)
							sd_cut(g_RowCell[g_RowNum][0],V2,"a name")
							sd_cut(g_RowCell[g_RowNum][1],V3,"a name")
							sd_cut(g_RowCell[g_RowNum][2],V4,"a name")
							g_RowNum++
						}
						else
							log_amx("[SIEGE] siege.ini: [names] holds %d property rows at most, '%s' is ignored",SD_ROWS,V1)
					}
					else
					{
						if(g_NpcRowNum < SD_NPCROWS)
						{
							sd_cut(g_NpcRowName[g_NpcRowNum],V1,"an npc name")
							sd_cut(g_NpcRowCell[g_NpcRowNum][0],V2,"a name")
							sd_cut(g_NpcRowCell[g_NpcRowNum][1],V3,"a name")
							sd_cut(g_NpcRowCell[g_NpcRowNum][2],V4,"a name")
							g_NpcRowNum++
						}
						else
							log_amx("[SIEGE] siege.ini: [names] holds %d npc rows at most, '%s' is ignored",SD_NPCROWS,V1)
					}
				}
				else if(equali(Key,"recruiter"))
				{
					// recruiter "<npc name>": the npc row of that name is a recruiting office
					new Found = -1
					for(new r;r < g_NpcRowNum;r++)
						if(equali(g_NpcRowName[r],V1))
							Found = r

					if(Num < 1 || Found < 0)
						log_amx("[SIEGE] siege.ini: recruiter '%s' in [names] is no npc row above it and is ignored",V1)
					else
						g_NpcRowRecruit[Found] = 1
				}
				else
					log_amx("[SIEGE] siege.ini: unknown key '%s' in [names] is ignored",Key)
			}
		}
	}

	fclose(File)
}

// the boxes of zones.ini, read as ARP_Zones reads them: a zone is its name on a line and then a block in braces with its two corners
sd_zones_load()
{
	new File = ARP_FileOpen("zones.ini","r")
	if(!File)
		return

	new Line[160],Key[24],Val[48],A[12],B[12],C[12],Name[SD_CELL],In,Zone = -1,Float:Lo[3],Float:Hi[3]

	while(!feof(File))
	{
		Line[0] = 0
		fgets(File,Line,159)
		trim(Line)

		if(!Line[0] || Line[0] == ';')
			continue

		if(Line[0] == '{')
		{
			In = 1
			Zone = -1

			if(g_Zones < SD_ZONES && Name[0])
			{
				Zone = g_Zones++
				copy(g_ZoneName[Zone],SD_CELL - 1,Name)
				for(new k;k < 3;k++)
				{
					g_ZoneMin[Zone][k] = 0.0
					g_ZoneMax[Zone][k] = 0.0
				}
			}

			continue
		}

		if(Line[0] == '}')
		{
			In = 0
			Name[0] = 0

			continue
		}

		if(In)
		{
			if(Zone < 0)
				continue

			Key[0] = 0
			Val[0] = 0
			parse(Line,Key,23,Val,47)
			A[0] = 0
			B[0] = 0
			C[0] = 0
			parse(Val,A,11,B,11,C,11)

			if(equali(Key,"boundaries1"))
			{
				Lo[0] = str_to_float(A)
				Lo[1] = str_to_float(B)
				Lo[2] = str_to_float(C)
				g_ZoneMin[Zone] = Lo
			}
			else if(equali(Key,"boundaries2"))
			{
				Hi[0] = str_to_float(A)
				Hi[1] = str_to_float(B)
				Hi[2] = str_to_float(C)
				g_ZoneMax[Zone] = Hi
			}
		}
		else
		{
			copy(Name,SD_CELL - 1,Line)
			remove_quotes(Name)
			trim(Name)
		}
	}

	fclose(File)

	// the corners in any order
	for(new z;z < g_Zones;z++)
		for(new k;k < 3;k++)
			if(g_ZoneMin[z][k] > g_ZoneMax[z][k])
			{
				new Float:Swap = g_ZoneMin[z][k]
				g_ZoneMin[z][k] = g_ZoneMax[z][k]
				g_ZoneMax[z][k] = Swap
			}
}

// ---------------------------------------------------------------------------------------------------------------------- the beat

// the switches and the letters, as the beat reads them
sd_cvars()
{
	g_CvSiege = get_pcvar_num(p_Siege) != 0
	g_CvScope = get_pcvar_num(p_Scope) != 0
	g_CvClose = get_pcvar_num(p_Close) != 0
	g_CvHolder = get_pcvar_num(p_Holder) != 0
	g_CvNames = get_pcvar_num(p_Names) != 0
	g_CvHud = get_pcvar_num(p_Hud) != 0
	g_CvHire = get_pcvar_num(p_Hire) != 0
	g_CvRecruit = get_pcvar_num(p_Recruit) != 0
	g_CvAny = g_CvSiege || g_CvClose || g_CvHolder || g_CvNames || g_CvHud || g_CvHire || g_CvRecruit

	if(!g_CvAny)
		return

	new Letters[JOB_ACCESSES + 1]

	get_cvar_string(g_PoliceAccessCvar,Letters,JOB_ACCESSES)
	g_CopMask[ARP_H9_HOLDER_MSR] = ARP_AccessToInt(Letters)
	get_cvar_string("arp_h9_insurgent_access",Letters,JOB_ACCESSES)
	g_CopMask[ARP_H9_HOLDER_INS] = ARP_AccessToInt(Letters)
	get_pcvar_string(p_CopsPro,Letters,JOB_ACCESSES)
	g_CopMask[ARP_H9_HOLDER_PRO] = ARP_AccessToInt(Letters)

	get_cvar_string("arp_medical_access",Letters,JOB_ACCESSES)
	g_MedMask = ARP_AccessToInt(Letters)
	copy(Letters,JOB_ACCESSES,"g")
	g_GMask = ARP_AccessToInt(Letters)

	g_CopAll = g_CopMask[ARP_H9_HOLDER_MSR] | g_CopMask[ARP_H9_HOLDER_INS] | g_CopMask[ARP_H9_HOLDER_PRO]
	g_HeadAll = g_HeadMask[ARP_H9_HOLDER_MSR] | g_HeadMask[ARP_H9_HOLDER_INS] | g_HeadMask[ARP_H9_HOLDER_PRO]
}

public sd_Beat()
{
	sd_cvars()

	// off is clean: what the plugin wrote to an NPC is put back and nothing else is done
	if(!g_CvAny)
	{
		sd_npc_restore()

		return
	}

	if(!g_Init || g_NoSiege)
		return

	if(!sd_towns())
		return

	sd_town_state()

	if(g_CvSiege || g_CvHolder || g_CvNames || g_CvClose)
		sd_props()

	if(g_CvNames || g_CvRecruit)
	{
		// the NPCs are looked for again every few beats: they are made by another plugin
		if(!(g_NpcBeat++ % SD_NPC_EVERY))
			sd_npc_scan()

		sd_npc_beat()
	}
	else
		sd_npc_restore()

	if(g_Built && !g_Reported && ++g_BuiltBeats >= SD_REPORT_BEATS)
		sd_report()
}

// the towns of ARP_Siege, once it has any: their keys, the zone boxes of their names
sd_towns()
{
	if(g_Towns > 0)
		return 1

	new Count = ARP_H9_TownCount()
	if(g_NoSiege || Count <= 0)
		return 0

	if(Count > SD_TOWNS)
		Count = SD_TOWNS

	for(new t;t < Count;t++)
	{
		g_TownKey[t][0] = 0
		ARP_H9_TownKey(t,g_TownKey[t],7)

		g_TownZone[t][0] = 0
		g_TownBox[t] = -1
		g_Holder[t] = ARP_H9_HOLDER_MSR

		for(new i;i < g_IniTowns;i++)
			if(equali(g_IniTownKey[i],g_TownKey[t]))
				copy(g_TownZone[t],SD_CELL - 1,g_IniTownZone[i])

		if(g_TownZone[t][0])
			for(new z;z < g_Zones;z++)
				if(equali(g_ZoneName[z],g_TownZone[t]))
					g_TownBox[t] = z
	}

	g_Towns = Count

	return 1
}

// the holder, the siege and the claimant of every town, from ARP_Siege
sd_town_state()
{
	for(new t;t < g_Towns;t++)
	{
		g_Holder[t] = sd_holder_of(ARP_H9_TownHolder(g_TownKey[t]))
		g_Siege[t] = ARP_H9_SiegeOn(g_TownKey[t]) ? 1 : 0
		g_Claim[t] = sd_claimant_of(ARP_H9_TownClaimantId(g_TownKey[t]))
	}

	sd_recount()
}

stock sd_holder_of(Faction)
	return (Faction > ARP_H9_SIDE_BASE || (Faction >= ARP_H9_HOLDER_MSR && Faction <= ARP_H9_HOLDER_PRO)) ? Faction : ARP_H9_HOLDER_MSR

// whose column of siege.ini a holder has: a player-made faction has none of its own and takes the Proletarians', with its title where a name stands
stock sd_col(Holder)
	return Holder > ARP_H9_SIDE_BASE ? ARP_H9_HOLDER_PRO : Holder

// siege.ini's words for the Proletarians, with the title of the player-made faction that holds the town in place of their "who" ("Labor Protection Gate": "Iron Wolves Gate")
stock sd_titled(Holder,Text[],Len)
{
	new Title[33]

	if(Holder <= ARP_H9_SIDE_BASE || !ARP_H9_FactionTitle(Holder - ARP_H9_SIDE_BASE,Title,32))
		return

	for(new i;Title[i];i++)
		if(Title[i] == '%')
			Title[i] = '?'

	if(g_FacWho[ARP_H9_HOLDER_PRO][0])
		replace(Text,Len,g_FacWho[ARP_H9_HOLDER_PRO],Title)
}

stock sd_claimant_of(Id)
	return (Id >= 1 && Id <= MAX_PLAYERS && g_Here[Id]) ? Id : 0

stock sd_recount()
{
	g_SiegeAny = 0

	for(new t;t < g_Towns;t++)
		if(g_Siege[t])
			g_SiegeAny++
}

stock sd_town_of(const Key[])
{
	for(new t;t < g_Towns;t++)
		if(equali(g_TownKey[t],Key))
			return t

	return -1
}

// ---------------------------------------------------------------------------------------------------------------------- the properties and the doors

// The property side of the tables, read again every beat (price, lock, owner, letters and town of every property), and the door side, built when the core has bound its doors and again when
// the number of properties or of doors changes.
sd_props()
{
	new Num = ARP_PropertyNum(),Doors = ARP_DoorNum()
	if(Num <= 0 || Doors <= 0)
		return

	if(Num > SD_PROPS)
	{
		log_amx("[SIEGE] the map has %d properties, the plugin follows the first %d",Num,SD_PROPS)
		Num = SD_PROPS
	}

	if(!g_Built || Num != g_PropN || Doors != g_DoorN)
		sd_map_doors(Num,Doors)

	new Auth[36],Key[8],Access,Kind

	for(new p = 1;p <= Num;p++)
	{
		Kind = SD_K_NONE

		if(!(g_PropFlag[p] & SD_F_NEVER) && ARP_PropertyGetPrice(p) == 0 && ARP_PropertyGetLocked(p))
		{
			Auth[0] = 0
			ARP_PropertyGetOwnerAuth(p,Auth,35)

			if(!Auth[0])
			{
				Access = ARP_PropertyGetAccess(p)

				if(Access & g_CopAll)
					Kind = SD_K_COP
				else if(Access & g_HeadAll)
					Kind = SD_K_LEAD
			}
		}

		g_PropKind[p] = Kind
		g_PropTown[p] = Kind ? ARP_H9_TownOfProperty(p,Key,7) : 0

		if(g_PropTown[p] > g_Towns)
			g_PropTown[p] = 0
	}

	g_Built = 1

	sd_log_tables(Num)
}

// the door side: every func_door of the map that has a name and a property, with what a name of siege.ini says of it and of its property
sd_map_doors(Num,Doors)
{
	arrayset(g_DoorProp,0,SD_ENTS)
	arrayset(g_DoorFlag,0,SD_ENTS)
	arrayset(g_DoorTurns,0,SD_ENTS)
	arrayset(g_DoorAuto,0,SD_ENTS)

	new Name[65],Tn[33],Ent,Prop

	for(new p = 1;p <= Num;p++)
	{
		g_PropFlag[p] = 0
		g_PropRow[p] = 0

		Name[0] = 0
		ARP_PropertyGetInternalName(p,Name,64)

		for(new i;i < g_ListNum;i++)
			if(equali(g_ListName[i],Name))
			{
				g_PropFlag[p] |= g_ListKind[i]
				g_ListHit[i] = 1
			}

		for(new r;r < g_RowNum;r++)
			if(equali(g_RowProp[r],Name))
			{
				g_PropRow[p] = r + 1
				g_RowHit[r] = 1
				g_RowIdx[r] = p
			}
	}

	for(new c;c < 2;c++)
	{
		Ent = 0

		while((Ent = find_ent_by_class(Ent,c ? "func_door_rotating" : "func_door")))
		{
			if(Ent >= SD_ENTS)
				continue

			Tn[0] = 0
			entity_get_string(Ent,EV_SZ_targetname,Tn,32)
			if(!Tn[0])
				continue

			// a door named by autoclose needs no property
			for(new i;i < g_ListNum;i++)
				if(g_ListKind[i] == SD_F_AUTO && equali(g_ListName[i],Tn))
				{
					g_DoorAuto[Ent] = 1
					g_ListHit[i] = 1
				}

			g_DoorTurns[Ent] = c
			entity_get_vector(Ent,EV_VEC_angles,g_DoorShut[Ent])
			g_DoorOpenAt[Ent] = 0.0

			Prop = ARP_PropertyMatch(Tn,Ent)
			if(Prop < 1 || Prop > Num)
				continue

			g_DoorProp[Ent] = Prop
			if(g_PropFlag[Prop] & SD_F_AUTO)
				g_DoorAuto[Ent] = 1

			for(new i;i < g_ListNum;i++)
				if(equali(g_ListName[i],Tn))
				{
					g_DoorFlag[Ent] |= g_ListKind[i]
					g_ListHit[i] = 1
				}
		}
	}

	g_PropN = Num
	g_DoorN = Doors
}

// The line of the tables: the cop properties of each town ("al 6, pc 4, xe 9") and, on its own line, the doors by class. Said when the tables are first built and again when a count changes.
sd_log_tables(Num)
{
	new Count[SD_TOWNS + 1],Doors[5],Line[160],Len

	for(new p = 1;p <= Num;p++)
		if(g_PropKind[p])
			Count[g_PropTown[p] ? g_PropTown[p] - 1 : SD_TOWNS]++

	for(new e = 1;e < SD_ENTS;e++)
		if(g_DoorProp[e])
			Doors[sd_class(e,g_DoorProp[e])]++

	new SameCops = g_LogDone,SameDoors = g_LogDone

	for(new t;t <= SD_TOWNS;t++)
		if(Count[t] != g_LogCops[t])
			SameCops = 0

	for(new k;k < 5;k++)
		if(Doors[k] != g_LogDoors[k])
			SameDoors = 0

	if(!SameCops)
	{
		for(new t;t < g_Towns;t++)
			Len += formatex(Line[Len],159 - Len,"%s%s %d",Len ? ", " : "",g_TownKey[t],Count[t])

		if(Count[SD_TOWNS])
			Len += formatex(Line[Len],159 - Len,"%sother %d",Len ? ", " : "",Count[SD_TOWNS])

		log_amx("[SIEGE] cop properties: %s",Line)
	}

	if(!SameDoors)
		log_amx("[SIEGE] cop doors: %d open, %d shut, %d leadership, %d never",Doors[SD_C_OPEN],Doors[SD_C_SHUT],Doors[SD_C_LEAD],Doors[SD_C_NEVER])

	for(new t;t <= SD_TOWNS;t++)
		g_LogCops[t] = Count[t]

	for(new k;k < 5;k++)
		g_LogDoors[k] = Doors[k]

	g_LogDone = 1
}

// the names of siege.ini that match nothing on the map, and the Ministry's names that are not the .sql's and npcs.ini's, said once
sd_report()
{
	g_Reported = 1

	new Ext[65]

	for(new i;i < g_ListNum;i++)
		if(!g_ListHit[i])
			log_amx("[SIEGE] siege.ini: [doors] %s '%s' is no door or property of this map",g_ListKind[i] == SD_F_NEVER ? "never" : (g_ListKind[i] == SD_F_AUTO ? "autoclose" : "shut"),g_ListName[i])

	for(new r;r < g_RowNum;r++)
	{
		if(!g_RowHit[r])
		{
			log_amx("[SIEGE] siege.ini: [names] property '%s' is no property of this map",g_RowProp[r])

			continue
		}

		Ext[0] = 0
		ARP_PropertyGetExternalName(g_RowIdx[r],Ext,64)

		if(!equal(Ext,g_RowCell[r][0]))
			log_amx("[SIEGE] siege.ini: '%s' says '%s', the .sql says '%s'",g_RowProp[r],g_RowCell[r][0],Ext)
	}

	sd_npc_scan()

	for(new r;r < g_NpcRowNum;r++)
		if(!g_NpcRowHit[r])
			log_amx("[SIEGE] siege.ini: [names] npc '%s' is no NPC of this map",g_NpcRowName[r])

	for(new i;i < g_Npcs;i++)
		if(!equal(g_NpcOrig[i],g_NpcRowCell[g_NpcRow[i]][0]))
			log_amx("[SIEGE] siege.ini: npc '%s' says '%s' for the Ministry, npcs.ini says '%s'",g_NpcRowName[g_NpcRow[i]],g_NpcRowCell[g_NpcRow[i]][0],g_NpcOrig[i])

	for(new i;i < g_Npcs;i++)
		if(g_NpcTown[i] < 0)
			log_amx("[SIEGE] siege.ini: the NPC '%s' stands in no zone of a town, so its name stays",g_NpcOrig[i])
}

// ---------------------------------------------------------------------------------------------------------------------- the decision

// 0 no answer, 1 passes, 2 open to everyone, 3 his letters do not open it; id is 0 for what 2 to 4, which write the words
public ARP_H9_DoorAsk(id,property,door,what,text[],len)
{
	if(what == 1)
		return sd_pass(id,property,door)

	return sd_words(property,door,what,text,len)
}

// the class of a door of a property: from the door's own entry and its property's
sd_class(door,prop)
{
	if(door < 1 || door >= SD_ENTS || prop < 1 || prop > SD_PROPS || g_DoorProp[door] != prop)
		return SD_C_NONE

	new Flags = g_DoorFlag[door] | g_PropFlag[prop]
	if(Flags & SD_F_NEVER)
		return SD_C_NEVER

	switch(g_PropKind[prop])
	{
		case SD_K_COP:
			return (Flags & SD_F_SHUT) ? SD_C_SHUT : SD_C_OPEN
		case SD_K_LEAD:
			return SD_C_LEAD
	}

	return SD_C_NONE
}

// The side a player stands on: ARP_H9_SideOf while team play runs. Without it the core's rule from here: a police, medical or g letter is the Ministry's, a letter of
// arp_h9_insurgent_access the Insurrection's (the job comes first), else his player-made faction's, else the Proletarians'
stock sd_side(id)
{
	new Side = ARP_H9_SideOf(id)
	if(Side)
		return Side

	new Access = ARP_GetUserAccess(id)
	if(Access & (g_CopMask[ARP_H9_HOLDER_MSR] | g_MedMask | g_GMask))
		return ARP_H9_HOLDER_MSR
	if(Access & g_CopMask[ARP_H9_HOLDER_INS])
		return ARP_H9_HOLDER_INS

	new Faction = ARP_H9_FactionOf(id)

	return Faction ? ARP_H9_SIDE_BASE + Faction : ARP_H9_HOLDER_PRO
}

// what 1: memory and a few natives
sd_pass(id,property,door)
{
	if(!g_Built || (!g_CvSiege && !g_CvHolder) || id < 1 || id > MAX_PLAYERS || !g_Here[id])
		return 0

	new Cls = sd_class(door,property)
	if(Cls == SD_C_NONE || Cls == SD_C_NEVER)
		return 0

	new Town = g_PropTown[property] - 1
	if(Town < 0)
		return 0

	new Holder = g_Holder[Town]

	if(g_CvSiege && Cls == SD_C_OPEN && (g_CvScope ? g_SiegeAny : g_Siege[Town]))
		return 2

	if(!g_CvHolder)
		return 0

	new Side = sd_side(id)

	if(g_Claim[Town] == id && Side == Holder && (Cls != SD_C_LEAD || Holder == ARP_H9_HOLDER_PRO))
		return 1

	// the Ministry's own letters are the property rows' letters: the core's test passes whoever has them. Its Medical Division (the medical letter, no police letter)
	// passes the same doors, but no leadership room
	if(Holder == ARP_H9_HOLDER_MSR)
		return (Cls != SD_C_LEAD && g_MedMask && (ARP_GetUserAccess(id) & g_MedMask) && Side == ARP_H9_HOLDER_MSR) ? 1 : 0

	// a player-made faction has no letters: its members pass, and the leader's rooms are the claimant's and the ranks' that have the right
	if(Holder > ARP_H9_SIDE_BASE)
	{
		if(Side != Holder)
			return 3

		return (Cls != SD_C_LEAD || g_Claim[Town] == id || (ARP_H9_FactionRights(id) & FACTION_TOWN)) ? 1 : 3
	}

	new Letters = (Cls == SD_C_LEAD) ? g_HeadMask[Holder] : g_CopMask[Holder]

	if(Letters && (ARP_GetUserAccess(id) & Letters))
		return 1

	return 3
}

// what 2 (the heading), 3 (the affiliation) and 4 (the restricted word): the words of the holder, for the cop properties, under any holder but the Ministry
sd_words(property,door,what,text[],len)
{
	if(!g_Built || !g_CvNames || len < 2 || what < 2 || what > 4 || property < 1 || property > SD_PROPS)
		return 0

	new Kind = g_PropKind[property]
	if(!Kind)
		return 0

	if(door > 0 && sd_class(door,property) == SD_C_NEVER)
		return 0

	new Town = g_PropTown[property] - 1
	if(Town < 0)
		return 0

	new Holder = g_Holder[Town]
	if(Holder == ARP_H9_HOLDER_MSR)
		return 0

	switch(what)
	{
		case 2:
		{
			new Row = g_PropRow[property] - 1
			if(Row < 0 || !g_RowCell[Row][sd_col(Holder) - 1][0])
				return 0

			copy(text,len - 1,g_RowCell[Row][sd_col(Holder) - 1])
			sd_titled(Holder,text,len - 1)
		}
		case 3:
		{
			if(Holder > ARP_H9_SIDE_BASE)
				return ARP_H9_FactionTitle(Holder - ARP_H9_SIDE_BASE,text,len - 1) ? 1 : 0

			if(!g_FacAff[Holder][0])
				return 0

			copy(text,len - 1,g_FacAff[Holder])
		}
		default:
		{
			if(Holder > ARP_H9_SIDE_BASE && Kind != SD_K_LEAD)
				return ARP_H9_FactionTitle(Holder - ARP_H9_SIDE_BASE,text,len - 1) ? 1 : 0

			Holder = sd_col(Holder)

			new Word = (Kind == SD_K_LEAD) ? g_FacHeadWho[Holder][0] : g_FacWho[Holder][0]
			if(!Word)
				return 0

			copy(text,len - 1,(Kind == SD_K_LEAD) ? g_FacHeadWho[Holder] : g_FacWho[Holder])
		}
	}

	return 1
}

// The claimant of a town that the Proletarians hold hires and fires the jobs that carry their cop letter, while his team is theirs. Asked by arp_employ and arp_fire after the stock test said no.
public ARP_H9_JobRight(id,jobid)
{
	if(!get_pcvar_num(p_Hire) || g_NoSiege || id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || !ARP_ValidJobId(jobid))
		return 0

	new Letters[JOB_ACCESSES + 1]
	get_pcvar_string(p_CopsPro,Letters,JOB_ACCESSES)
	new Mask = ARP_AccessToInt(Letters)

	if(!Mask || !(ARP_GetJobAccess(jobid) & Mask) || !sd_towns() || sd_side(id) != ARP_H9_HOLDER_PRO)
		return 0

	for(new t;t < g_Towns;t++)
		if(ARP_H9_TownHolder(g_TownKey[t]) == ARP_H9_HOLDER_PRO && ARP_H9_TownClaimantId(g_TownKey[t]) == id)
			return 1

	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- the forwards of ARP_Siege

public ARP_H9_TownChanged(const town[],oldfaction,newfaction,claimant)
{
	#pragma unused oldfaction

	if(!sd_towns())
		return

	new t = sd_town_of(town)
	if(t < 0)
		return

	g_Holder[t] = sd_holder_of(newfaction)
	g_Claim[t] = sd_claimant_of(claimant)
}

public ARP_H9_SiegeChanged(const town[],on,const why[])
{
	#pragma unused why

	if(!sd_towns())
		return

	new t = sd_town_of(town)
	if(t < 0)
		return

	g_Siege[t] = on ? 1 : 0
	sd_recount()

	if(on || !g_Built || !get_pcvar_num(p_Close))
		return

	// with the scope of every town, the pass is for the end of the last siege
	if(get_pcvar_num(p_Scope))
	{
		if(!g_SiegeAny)
			sd_pass_start(-1)
	}
	else
		sd_pass_start(t)
}

// ---------------------------------------------------------------------------------------------------------------------- the auto-close

// Once a second: a door of a town's state property (a cop property with a town, the Lord Minister's rooms among them) or one named by autoclose in [doors]
// (never one of a never entry) that has stood open at rest for
// arp_h9_doors_autoclose seconds, with nobody in it, is used once, which shuts it. A brush door is open when its origin is off its shut place, a rotating one when
// its angles are off the map's; one still moving waits. A door that shuts by itself first is simply seen shut
public sd_AutoClose()
{
	new Secs = get_pcvar_num(p_AutoClose)
	if(Secs < 1 || !g_Built)
		return

	new By = sd_presser(-1)
	if(!By)
		return

	new Float:Now = get_gametime(),Float:Org[3],Float:Vel[3],Float:Ang[3],bool:Open,Prop,DoorCls
	for(new e = 1;e < SD_ENTS;e++)
	{
		if(!is_valid_ent(e))
			continue
		Prop = g_DoorProp[e]
		if(!g_DoorAuto[e])
		{
			// the whitelist: a door of a town's state property, the ones a siege claims
			if(!Prop || g_PropTown[Prop] < 1)
				continue
			DoorCls = sd_class(e,Prop)
			if(DoorCls != SD_C_OPEN && DoorCls != SD_C_SHUT && DoorCls != SD_C_LEAD)
				continue
		}
		else if(Prop && (g_DoorFlag[e] | g_PropFlag[Prop]) & SD_F_NEVER)
			continue

		entity_get_vector(e,EV_VEC_origin,Org)
		if(g_DoorTurns[e])
		{
			entity_get_vector(e,EV_VEC_avelocity,Vel)
			entity_get_vector(e,EV_VEC_angles,Ang)
			Open = floatabs(Ang[0] - g_DoorShut[e][0]) + floatabs(Ang[1] - g_DoorShut[e][1]) + floatabs(Ang[2] - g_DoorShut[e][2]) > 1.0
		}
		else
		{
			entity_get_vector(e,EV_VEC_velocity,Vel)
			Open = vector_length(Org) > 1.0
		}

		if(!Open || vector_length(Vel) > 0.0)
		{
			g_DoorOpenAt[e] = 0.0
			continue
		}
		if(g_DoorOpenAt[e] == 0.0)
		{
			g_DoorOpenAt[e] = Now
			continue
		}
		if(Now - g_DoorOpenAt[e] < float(Secs))
			continue
		// a rotating door's origin says nothing of how far it turned: its box where it stands is where it is
		if(g_DoorTurns[e])
			Org[0] = Org[1] = Org[2] = 0.0
		if(sd_player_near(e,Org))
			continue

		g_DoorOpenAt[e] = 0.0
		force_use(By,e)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the close-up pass

// the pass for a town (slot -1: every town): the first run now, the others after SD_PASS_GAP and twice that
sd_pass_start(Slot)
{
	new Base = SD_TASK_PASS + (Slot < 0 ? SD_TOWNS : Slot) * 4

	for(new s;s < 3;s++)
		remove_task(Base + s)

	new Param[2]
	Param[0] = Slot

	for(new s = 1;s < 3;s++)
	{
		Param[1] = s
		set_task(SD_PASS_GAP * s,"sd_PassRun",Base + s,Param,2)
	}

	Param[1] = 0
	sd_PassRun(Param)
}

public sd_PassRun(Param[])
{
	new Slot = Param[0],By = sd_presser(Slot),Prop,Town

	if(!By)
		return

	for(new e = 1;e < SD_ENTS;e++)
	{
		Prop = g_DoorProp[e]
		if(!Prop || sd_class(e,Prop) != SD_C_OPEN)
			continue

		Town = g_PropTown[Prop] - 1
		if(Town < 0 || (Slot >= 0 && Town != Slot))
			continue

		// a town that is in siege again is not shut
		if(g_CvScope ? g_SiegeAny : g_Siege[Town])
			continue

		sd_pass_door(e,By)
	}
}

// the player a door is used by: the claimant when he is in the game, else any connected player; 0 when nobody is
sd_presser(Slot)
{
	if(Slot >= 0 && g_Claim[Slot] && is_user_connected(g_Claim[Slot]))
		return g_Claim[Slot]

	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id))
			return id

	return 0
}

// A door that stands open at rest and has nobody near it is used once (ARP_JailMod tells an open cage by its origin and a moving one by its velocity, and the core uses a door with force_use).
// The origin of a brush door is how far it stands from its shut place; a func_door_rotating turns instead, so the pass leaves it as it is.
sd_pass_door(Ent,By)
{
	if(g_DoorTurns[Ent] || !is_valid_ent(Ent))
		return

	new Float:Org[3],Float:Vel[3]
	entity_get_vector(Ent,EV_VEC_origin,Org)
	entity_get_vector(Ent,EV_VEC_velocity,Vel)

	if(vector_length(Vel) > 0.0 || vector_length(Org) <= 1.0)
		return

	if(sd_player_near(Ent,Org))
		return

	force_use(By,Ent)
}

// whether a living player stands within SD_PASS_MARGIN units of the door, where it is and where it shuts (a brush door's origin is how far it has moved from its shut place)
sd_player_near(Ent,const Float:Org[3])
{
	new Float:Min[3],Float:Max[3],Float:Lo[3],Float:Hi[3]
	entity_get_vector(Ent,EV_VEC_absmin,Min)
	entity_get_vector(Ent,EV_VEC_absmax,Max)

	for(new k;k < 3;k++)
	{
		Lo[k] = floatmin(Min[k],Min[k] - Org[k]) - SD_PASS_MARGIN
		Hi[k] = floatmax(Max[k],Max[k] - Org[k]) + SD_PASS_MARGIN
	}

	new Players[MAX_PLAYERS],Num,Float:P[3]
	get_players(Players,Num,"a")

	for(new i;i < Num;i++)
	{
		entity_get_vector(Players[i],EV_VEC_origin,P)

		if(P[0] >= Lo[0] && P[0] <= Hi[0] && P[1] >= Lo[1] && P[1] <= Hi[1] && P[2] >= Lo[2] && P[2] <= Hi[2])
			return 1
	}

	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- the NPCs

stock sd_npc_known(Ent)
{
	for(new i;i < g_Npcs;i++)
		if(g_NpcEnt[i] == Ent)
			return 1

	return 0
}

// the town whose zone box holds the NPC
stock sd_npc_town(Ent)
{
	new Float:Org[3],Box
	entity_get_vector(Ent,EV_VEC_origin,Org)

	for(new t;t < g_Towns;t++)
	{
		Box = g_TownBox[t]
		if(Box < 0)
			continue

		if(Org[0] > g_ZoneMin[Box][0] && Org[1] > g_ZoneMin[Box][1] && Org[2] > g_ZoneMin[Box][2] && Org[0] < g_ZoneMax[Box][0] && Org[1] < g_ZoneMax[Box][1] && Org[2] < g_ZoneMax[Box][2])
			return t
	}

	return -1
}

// the NPCs that the [names] npc rows name, found by the name they have now (the name of the Ministry's row): the original is kept to put back
sd_npc_scan()
{
	if(!g_NpcRowNum)
		return

	new Ent,Name[SD_CELL]

	while((Ent = find_ent_by_class(Ent,"arp_npc")))
	{
		if(sd_npc_known(Ent))
			continue

		Name[0] = 0
		entity_get_string(Ent,EV_SZ_noise1,Name,32)

		for(new r;r < g_NpcRowNum;r++)
		{
			if(!equali(Name,g_NpcRowName[r]))
				continue

			g_NpcRowHit[r]++

			if(g_Npcs < SD_NPCS)
			{
				g_NpcEnt[g_Npcs] = Ent
				g_NpcRow[g_Npcs] = r
				copy(g_NpcOrig[g_Npcs],SD_CELL - 1,Name)
				g_NpcTown[g_Npcs] = sd_npc_town(Ent)
				g_NpcCur[g_Npcs] = 0
				entity_get_string(Ent,EV_SZ_model,g_NpcModel[g_Npcs],64)
				g_Npcs++
			}

			break
		}
	}
}

// what an NPC wears now: 0 its own name and model, else the holder times 4 plus 1 for the holder's name and 2 for a recruiter's model
stock sd_npc_want(i)
{
	new Holder = (g_NpcTown[i] >= 0) ? g_Holder[g_NpcTown[i]] : ARP_H9_HOLDER_MSR
	if(Holder == ARP_H9_HOLDER_MSR)
		return 0

	new Flags = (g_CvNames ? 1 : 0) | ((g_CvRecruit && g_NpcRowRecruit[g_NpcRow[i]]) ? 2 : 0)

	return Flags ? Holder * 4 + Flags : 0
}

// whether an NPC of the map wears the model, so that it is precached and may be put on another
stock sd_model_worn(const Model[])
{
	new Ent,Worn[65]
	while((Ent = find_ent_by_class(Ent,"arp_npc")))
	{
		Worn[0] = 0
		entity_get_string(Ent,EV_SZ_model,Worn,64)
		if(equali(Worn,Model))
			return 1
	}

	return 0
}

// puts a model on an NPC and keeps its size (setting a model may set the box)
stock sd_npc_model(Ent,const Model[])
{
	new Float:Min[3],Float:Max[3],Now[65]
	entity_get_string(Ent,EV_SZ_model,Now,64)
	if(equali(Now,Model))
		return

	entity_get_vector(Ent,EV_VEC_mins,Min)
	entity_get_vector(Ent,EV_VEC_maxs,Max)
	entity_set_model(Ent,Model)
	entity_set_size(Ent,Min,Max)
}

// each NPC has the name (and a recruiter the model) of the holder of its town, its own under the Ministry and when the switches are off
sd_npc_beat()
{
	new Want,Holder,Col,Row,Name[64]

	for(new i;i < g_Npcs;i++)
	{
		if(!is_valid_ent(g_NpcEnt[i]))
			continue

		Want = sd_npc_want(i)
		if(Want == g_NpcCur[i])
			continue

		Row = g_NpcRow[i]
		Holder = Want / 4
		Col = Holder ? sd_col(Holder) : 0

		if(!(Want & 1) || !g_NpcRowCell[Row][Col - 1][0])
			entity_set_string(g_NpcEnt[i],EV_SZ_noise1,g_NpcOrig[i])
		else
		{
			copy(Name,charsmax(Name),g_NpcRowCell[Row][Col - 1])
			sd_titled(Holder,Name,charsmax(Name))
			entity_set_string(g_NpcEnt[i],EV_SZ_noise1,Name)
		}

		if((Want & 2) && g_FacRecModel[Col][0] && sd_model_worn(g_FacRecModel[Col]))
			sd_npc_model(g_NpcEnt[i],g_FacRecModel[Col])
		else if(g_NpcModel[i][0])
			sd_npc_model(g_NpcEnt[i],g_NpcModel[i])

		g_NpcCur[i] = Want
	}
}

// every NPC that has another name or model than its own gets it back
sd_npc_restore()
{
	for(new i;i < g_Npcs;i++)
	{
		if(!g_NpcCur[i])
			continue

		if(is_valid_ent(g_NpcEnt[i]))
		{
			entity_set_string(g_NpcEnt[i],EV_SZ_noise1,g_NpcOrig[i])
			if(g_NpcModel[i][0])
				sd_npc_model(g_NpcEnt[i],g_NpcModel[i])
		}

		g_NpcCur[i] = 0
	}
}

// ARP_NPCs (callfunc), when someone uses a recruiting office: 0 the office offers its own job; 1 it offers Job (the holder's); 2 it offers none, Why says who hires
public SD_RecruitJob(Ent,Job[],JLen,Why[],WLen)
{
	if(!g_CvRecruit || !g_Init || g_NoSiege)
		return 0

	for(new i;i < g_Npcs;i++)
	{
		if(g_NpcEnt[i] != Ent || !g_NpcRowRecruit[g_NpcRow[i]] || g_NpcTown[i] < 0)
			continue

		new Holder = g_Holder[g_NpcTown[i]]
		if(Holder == ARP_H9_HOLDER_MSR)
			return 0

		if(Holder > ARP_H9_SIDE_BASE)
		{
			new Title[33]
			if(!ARP_H9_FactionTitle(Holder - ARP_H9_SIDE_BASE,Title,32))
				copy(Title,32,"another faction")
			formatex(Why,WLen,"This office serves %s now. Ask its leaders to join.",Title)
			return 2
		}

		if(!g_FacRecJob[Holder][0])
		{
			new Who[SD_CELL]
			copy(Who,SD_CELL - 1,g_FacHeadWho[Holder][0] ? g_FacHeadWho[Holder] : "its head")
			if(Who[0] >= 'a' && Who[0] <= 'z')
				Who[0] -= 32
			formatex(Why,WLen,"This office serves %s now. %s hires.",g_FacWho[Holder][0] ? g_FacWho[Holder] : g_FacName[Holder],Who)
			return 2
		}

		copy(Job,JLen,g_FacRecJob[Holder])
		return 1
	}

	return 0
}

// ARP_H9Guards (callfunc): the side a recruiting office serves under its town's holder (arp_h9_holder_recruit): that holder; 0 when the office keeps its own post
public SD_OfficeHolder(Ent)
{
	if(!g_CvRecruit || !g_Init || g_NoSiege)
		return 0

	for(new i;i < g_Npcs;i++)
		if(g_NpcEnt[i] == Ent && g_NpcRowRecruit[g_NpcRow[i]] && g_NpcTown[i] >= 0)
			return g_Holder[g_NpcTown[i]]

	return 0
}

// ARP_H9Guards (callfunc): the key of the town whose zone box holds the point, written to Key; 0 when the point is in no town
public SD_TownAtPoint(Float:X,Float:Y,Float:Z,Key[],Len)
{
	Key[0] = 0
	if(!g_Init || g_NoSiege)
		return 0

	for(new t,Box;t < g_Towns;t++)
	{
		Box = g_TownBox[t]
		if(Box < 0)
			continue

		if(X > g_ZoneMin[Box][0] && Y > g_ZoneMin[Box][1] && Z > g_ZoneMin[Box][2] && X < g_ZoneMax[Box][0] && Y < g_ZoneMax[Box][1] && Z < g_ZoneMax[Box][2])
		{
			copy(Key,Len,g_TownKey[t])
			return 1
		}
	}

	return 0
}

// ---------------------------------------------------------------------------------------------------------------------- the HUD

// "Held by: <name>" under the Location line, for the town whose zone the player is in
public sd_EventHud(const name[],const data[],len)
{
	#pragma unused name, len

	if(!g_CvHud || !g_Towns || g_NoZone)
		return

	new id = data[0]
	if(data[1] != HUD_PRIM || id < 1 || id > MAX_PLAYERS || !is_user_alive(id) || !ARP_PlayerReady(id))
		return

	// an adventure map (arp_h9_adventure_on) has no towns: no holder on its panel
	if(get_cvar_num("arp_h9_adventure_on") > 0)
		return

	new Zone[SD_CELL]
	ARP_GetUserZone(id,Zone,SD_CELL - 1)
	if(!Zone[0])
		return

	for(new t;t < g_Towns;t++)
	{
		if(!g_TownZone[t][0] || !equali(Zone,g_TownZone[t]))
			continue

		new Held[64]
		if(g_Holder[t] <= ARP_H9_SIDE_BASE)
			copy(Held,charsmax(Held),g_FacName[g_Holder[t]])
		else
			ARP_H9_FactionTitle(g_Holder[t] - ARP_H9_SIDE_BASE,Held,charsmax(Held))

		if(Held[0])
			ARP_AddHudItem(id,HUD_PRIM,0,"Held by: %s%s",Held,g_Siege[t] ? " (sieged)" : "")

		return
	}
}
