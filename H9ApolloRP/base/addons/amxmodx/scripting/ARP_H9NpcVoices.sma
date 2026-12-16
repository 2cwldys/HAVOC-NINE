#include <amxmodx>
#include <engine>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_NPCs>

// H9: ARP_H9NpcVoices -- the NPCs of Apollo RP speak. What they say is a line of npc_lines.txt. The players near enough to hear it read it in their event log (msscript's command msscript_log;
// in the chat on a server without msscript), whether voices are on or not. It is heard as the recorded sound the line names, when that file is in the game, else spoken by each player's own
// game (h9_tts.amxx, H9Tts_Say; its switch is h9_tts_npcs).
//
// WHEN: a player uses an NPC (greet), walks away from it (bye), buys (sale), sells (buy), is healed (heal), joins or leaves a faction (join, leave), has too little money (poor) or no room
// (full), begins to rob it (rob), and now and then while somebody is near (idle, arp_h9_npcvoice_idle). Greet, bye, rob and idle come from the core's events and from where the players are; the
// others from the event NPC_Tells of ARP_NPCs: the player, the NPC, and a number, the place of the word in g_Words.
//
// npc_lines.txt is the map's own file, configs\arp\maps\<map>\npc_lines.txt, else configs\arp\npc_lines.txt (ARP_FileOpen's rule), read as the map starts and again by arp_h9_npcvoice_reload.
// Its head says how it is written.

#define SECTIONS 96
#define LINES 1200
#define LINE_LEN 400
#define NPCS 160
#define TICK 2.0
#define LOG_KIND 5           // the event log's blue
#define LOG_LEN 178          // characters of one line of it
#define GREET_AGAIN 90.0     // seconds before an NPC greets the same player again
#define BYE_DIST 220.0       // a player this far from the NPC he used has gone
#define BYE_LATE 600.0       // after this long without a word between them he gets no goodbye
#define IDLE_DIST 350.0      // a remark needs a living player this near
#define IDLE_QUIET 20.0      // seconds after its last word before an NPC remarks on something
#define IDLE_APART 6.0       // seconds between the remarks of any two
#define TURN_DIST 1000.0     // NPCs this near each other speak one after another: twice the distance a voice carries
#define TURN_LATE 12.0       // a line that has waited longer than this for its turn is not said
#define TURN_CHAR 0.062      // seconds a spoken character takes, and what comes before the voice starts and after it ends
#define TURN_REST 2.0

enum
{
	W_GREET = 0,
	W_SALE,
	W_POOR,
	W_BUY,
	W_HEAL,
	W_JOIN,
	W_LEAVE,
	W_FULL,
	W_BYE,
	W_ROB,
	W_IDLE,
	W_COUNT
}

new g_Words[W_COUNT][] = { "greet","sale","poor","buy","heal","join","leave","full","bye","rob","idle" }
// the word whose lines serve when there is none for this one, -1: it says nothing
new g_Else[W_COUNT] = { -1,-1,-1,W_SALE,W_SALE,W_SALE,W_BYE,-1,-1,-1,-1 }

// an NPC's handler, and the trade npc_lines.txt calls it; in two arrays, as the compiler gets one of three dimensions wrong
new g_Handlers[][] = { "EdekaHandle","BankHandle","DoctorHandle","GunshopHandle","AtmHandle","RecruiterHandle","_Port","_FuelPort","_Terminal" }
new g_Trades[][] = { "shop","bank","doctor","gunshop","atm","recruiter","port","fuel","terminal" }

new g_SectName[SECTIONS][33]      // a part of an NPC's name, or a trade
new bool:g_SectTrade[SECTIONS]
new g_SectVoice[SECTIONS][24]
new g_Sects

new Array:g_Text
new g_LineSect[LINES]
new g_LineWord[LINES]
new g_LineSound[LINES]            // its recording in g_Sounds, from 1; 0: none
new g_Lines

new Array:g_Sounds                // the recordings precached on this map
new bool:g_Started                // the map runs: nothing can be precached any more

new g_Npc[NPCS]                   // the entities
new Float:g_NextIdle[NPCS]
new Float:g_Spoke[NPCS]
new Float:g_Until[NPCS]           // when its voice ends
new g_Wait[NPCS]                  // the word it says once the others near it are done, from 1
new Float:g_WaitAt[NPCS]
new g_Last[NPCS][W_COUNT]         // the line it said last for each word, from 1
new g_Npcs
new Float:g_LookAt
new Float:g_LastIdle

new g_With[MAX_PLAYERS + 1]       // the NPC he used last, 0: he has left it
new Float:g_WithAt[MAX_PLAYERS + 1]
new g_Met[MAX_PLAYERS + 1]        // whom he was greeted by last, and when
new Float:g_MetAt[MAX_PLAYERS + 1]

new p_On
new p_Idle

public plugin_init()
{
	g_Started = true
	p_On = register_cvar("arp_h9_npcvoice","0")
	p_Idle = register_cvar("arp_h9_npcvoice_idle","150")
	register_srvcmd("arp_h9_npcvoice_reload","CmdReload",-1,"- reads npc_lines.txt again")
	register_srvcmd("arp_h9_npcvoice_show","CmdShow",-1,"- the NPCs, their trades and voices, and how many lines each has")
	register_srvcmd("arp_h9_npcvoice_say","CmdSay",-1,"<npc entity> <greet|sale|poor|buy|heal|join|leave|full|bye|rob|idle> - an NPC says one of its lines")
}

public ARP_Init()
{
	ARP_RegisterPlugin("NpcVoices",ARP_VERSION,"H9","The NPCs speak")

	g_Text = ArrayCreate(LINE_LEN)
	g_Sounds = ArrayCreate(64)
	lines_read()

	ARP_RegisterEvent("NPC_Use","EventUse")
	ARP_RegisterEvent("NPC_Tells","EventTells")
	ARP_RegisterEvent("Rob_Begin","EventRob")
	set_task(TICK,"Tick",_,_,_,"b")
	set_task(0.5,"TurnTick",_,_,_,"b")
}

public ARP_Error(const Reason[])
	pause("d")

public client_putinserver(id)
{
	g_With[id] = 0
	g_Met[id] = 0
}

// ---------------------------------------------------------------------------------------------------------------------- npc_lines.txt

lines_read()
{
	ArrayClear(g_Text)
	g_Sects = 0
	g_Lines = 0
	arrayset(g_LineSect,0,LINES)
	for(new n;n < NPCS;n++)
		arrayset(g_Last[n],0,W_COUNT)

	new File = ARP_FileOpen("npc_lines.txt","r")
	if(!File)
	{
		log_amx("[ARP] npc_lines.txt is missing: the NPCs have nothing to say")
		return
	}

	new Buffer[LINE_LEN + 40],Key[40],Text[LINE_LEN],No,Sect = -1
	while(!feof(File))
	{
		Buffer[0] = 0
		fgets(File,Buffer,charsmax(Buffer))
		No++
		trim(Buffer)
		if(!Buffer[0] || Buffer[0] == ';')
			continue

		if(Buffer[0] == '[')
		{
			new End = strlen(Buffer) - 1
			if(Buffer[End] == ']')
				Buffer[End] = 0
			strtok(Buffer[1],Key,charsmax(Key),Text,charsmax(Text),' ',1)
			trim(Text)
			new bool:Trade = bool:equali(Key,"trade")
			Sect = -1
			if((!Trade && !equali(Key,"name")) || !Text[0] || g_Sects >= SECTIONS)
			{
				log_amx("[ARP] npc_lines.txt, line %d: a section is [trade <trade>] or [name <a part of an NPC's name>], at most %d of them",No,SECTIONS)
				continue
			}
			Sect = g_Sects++
			g_SectTrade[Sect] = Trade
			copy(g_SectName[Sect],32,Text)
			g_SectVoice[Sect][0] = 0
			continue
		}

		strtok(Buffer,Key,charsmax(Key),Text,charsmax(Text),'=')
		trim(Key)
		trim(Text)
		if(Sect < 0 || !Text[0])
		{
			log_amx("[ARP] npc_lines.txt, line %d: not read",No)
			continue
		}
		if(equali(Key,"voice"))
		{
			copy(g_SectVoice[Sect],23,Text)
			continue
		}
		new Word = word_of(Key)
		if(Word < 0 || g_Lines >= LINES)
		{
			log_amx("[ARP] npc_lines.txt, line %d: %s",No,Word < 0 ? "no such word before the =" : "too many lines")
			continue
		}
		g_LineSound[g_Lines] = sound_of(Text,charsmax(Text),No)
		ArrayPushString(g_Text,Text)
		g_LineSect[g_Lines] = Sect
		g_LineWord[g_Lines++] = Word
	}
	fclose(File)
	log_amx("[ARP] NPC voices: %d lines in %d sections",g_Lines,g_Sects)
}

// takes the <sound> off the head of a line; its number in g_Sounds, 0 when there is none to play
sound_of(Text[],Len,No)
{
	new End = contain(Text,">"),Sound[64],Path[72]
	if(Text[0] != '<' || End < 2)
		return 0
	copy(Sound,min(End - 1,63),Text[1])
	new Rest[LINE_LEN]
	copy(Rest,LINE_LEN - 1,Text[End + 1])
	trim(Rest)
	copy(Text,Len,Rest)
	for(new s;s < ArraySize(g_Sounds);s++)
	{
		ArrayGetString(g_Sounds,s,Path,63)
		if(equali(Path,Sound))
			return s + 1
	}
	formatex(Path,71,"sound/%s",Sound)
	if(!file_exists(Path,true))
	{
		log_amx("[ARP] npc_lines.txt, line %d: %s is not in the game, the line is spoken by the game's own voices",No,Path)
		return 0
	}
	if(g_Started)
	{
		log_amx("[ARP] npc_lines.txt, line %d: %s plays from the next map on",No,Path)
		return 0
	}
	precache_sound(Sound)
	ArrayPushString(g_Sounds,Sound)
	return ArraySize(g_Sounds)
}

word_of(const Key[])
{
	for(new w;w < W_COUNT;w++)
		if(equali(Key,g_Words[w]))
			return w
	return -1
}

// ---------------------------------------------------------------------------------------------------------------------- the NPCs

npcs_look()
{
	new Old[NPCS],Float:Idle[NPCS],Float:Spoke[NPCS],Float:Until[NPCS],Wait[NPCS],Float:WaitAt[NPCS],Count = g_Npcs,Float:Now = get_gametime()
	static Last[NPCS][W_COUNT]
	for(new n;n < Count;n++)
	{
		Old[n] = g_Npc[n]
		Idle[n] = g_NextIdle[n]
		Spoke[n] = g_Spoke[n]
		Until[n] = g_Until[n]
		Wait[n] = g_Wait[n]
		WaitAt[n] = g_WaitAt[n]
		for(new w;w < W_COUNT;w++)
			Last[n][w] = g_Last[n][w]
	}
	g_Npcs = 0
	new Classes[2][] = { "arp_npc","arp_zone" }
	for(new c;c < 2;c++)
	{
		new Ent
		while((Ent = find_ent_by_class(Ent,Classes[c])) && g_Npcs < NPCS)
		{
			new i = g_Npcs++,k
			g_Npc[i] = Ent
			while(k < Count && Old[k] != Ent)
				k++
			g_NextIdle[i] = k < Count ? Idle[k] : Now + random_float(10.0,60.0)
			g_Spoke[i] = k < Count ? Spoke[k] : 0.0
			g_Until[i] = k < Count ? Until[k] : 0.0
			g_Wait[i] = k < Count ? Wait[k] : 0
			g_WaitAt[i] = k < Count ? WaitAt[k] : 0.0
			for(new w;w < W_COUNT;w++)
				g_Last[i][w] = k < Count ? Last[k][w] : 0
		}
	}
	g_LookAt = Now + 30.0
}

npc_index(Ent)
{
	for(new Pass;Pass < 2;Pass++)
	{
		for(new n;n < g_Npcs;n++)
			if(g_Npc[n] == Ent)
				return n
		if(!Pass)
			npcs_look()
	}
	return -1
}

npc_trade(Ent,Trade[],Len)
{
	new Handler[32]
	entity_get_string(Ent,EV_SZ_noise,Handler,31)
	copy(Trade,Len,Handler)
	for(new t;t < sizeof g_Handlers;t++)
		if(equal(Handler,g_Handlers[t]))
			copy(Trade,Len,g_Trades[t])
}

// its sections, the best first: those whose words are in its name, the longest first, then its trade's
npc_sections(Ent,Sects[],Max)
{
	new Name[33],Trade[32],Count
	entity_get_string(Ent,EV_SZ_noise1,Name,32)
	npc_trade(Ent,Trade,31)
	for(new s;s < g_Sects && Count < Max;s++)
	{
		if(g_SectTrade[s] || containi(Name,g_SectName[s]) == -1)
			continue
		new At = Count++
		while(At > 0 && strlen(g_SectName[Sects[At - 1]]) < strlen(g_SectName[s]))
		{
			Sects[At] = Sects[At - 1]
			At--
		}
		Sects[At] = s
	}
	for(new s;s < g_Sects && Count < Max;s++)
		if(g_SectTrade[s] && equali(Trade,g_SectName[s]))
			Sects[Count++] = s
	return Count
}

// a line for the word out of the first of its sections that has any, not the one it said last; -1: it has none
npc_line(n,Word)
{
	new Sects[8],Count = npc_sections(g_Npc[n],Sects,8)
	for(new w = Word;w >= 0;w = g_Else[w])
	{
		for(new s;s < Count;s++)
		{
			new Pick = -1,Num
			for(new l;l < g_Lines;l++)
			{
				if(g_LineSect[l] != Sects[s] || g_LineWord[l] != w)
					continue
				if(l + 1 == g_Last[n][w])
				{
					if(Pick < 0)
						Pick = l
					continue
				}
				if(!random(++Num))
					Pick = l
			}
			if(Pick >= 0)
			{
				g_Last[n][w] = Pick + 1
				return Pick
			}
		}
	}
	return -1
}

// whether another NPC near this one is still speaking
bool:npc_others(n)
{
	new Float:Now = get_gametime()
	for(new o;o < g_Npcs;o++)
		if(o != n && Now < g_Until[o] && is_valid_ent(g_Npc[o]) && entity_range(g_Npc[o],g_Npc[n]) < TURN_DIST)
			return true
	return false
}

// Says a line of the word, or keeps the word until the others near it are done. A remark and a goodbye are not kept, a robbery's line does not wait.
bool:npc_turn(Ent,Word)
{
	new n = npc_index(Ent)
	if(n < 0)
		return false
	if(Word == W_ROB || !npc_others(n))
	{
		g_Wait[n] = 0
		return npc_say(Ent,Word)
	}
	if(Word == W_IDLE || Word == W_BYE)
		return false
	g_Wait[n] = Word + 1
	g_WaitAt[n] = get_gametime()
	return true
}

public TurnTick()
{
	new Float:Now = get_gametime()
	for(new n;n < g_Npcs;n++)
	{
		if(!g_Wait[n])
			continue
		if(!get_pcvar_num(p_On) || !is_valid_ent(g_Npc[n]) || Now - g_WaitAt[n] > TURN_LATE)
			g_Wait[n] = 0
		else if(!npc_others(n))
		{
			new Word = g_Wait[n] - 1
			g_Wait[n] = 0
			npc_say(g_Npc[n],Word)
		}
	}
}

bool:npc_say(Ent,Word)
{
	new n = npc_index(Ent)
	// a salesman of msscript's (arp_h9_salesmen) who is dead: iuser2 -1 until he is back
	if(n < 0 || entity_get_int(Ent,EV_INT_iuser2) < 0)
		return false
	new Line = npc_line(n,Word)
	if(Line < 0)
		return false

	new Text[LINE_LEN],Voice[24],Sects[8],Count = npc_sections(Ent,Sects,8)
	ArrayGetString(g_Text,Line,Text,charsmax(Text))
	for(new s;s < Count && !Voice[0];s++)
		copy(Voice,23,g_SectVoice[Sects[s]])

	g_Spoke[n] = get_gametime()
	g_Until[n] = floatmax(g_Until[n],g_Spoke[n]) + TURN_REST + strlen(Text) * TURN_CHAR
	npc_text(Ent,Text)
	if(g_LineSound[Line])
	{
		new Sound[64]
		ArrayGetString(g_Sounds,g_LineSound[Line] - 1,Sound,63)
		emit_sound(Ent,CHAN_VOICE,Sound,1.0,ATTN_NORM,0,PITCH_NORM)
		return true
	}
	if(is_plugin_loaded("h9_tts.amxx",true) == INVALID_PLUGIN_ID || callfunc_begin("H9Tts_Say","h9_tts.amxx") != 1)
		return true
	callfunc_push_int(Ent)
	callfunc_push_str(Voice,false)
	callfunc_push_str(Text,false)
	callfunc_end()
	return true
}

// the words, for every living player who is near enough to hear them: h9_tts_npc_range, half of it through a wall
npc_text(Ent,const Text[])
{
	new Full[LINE_LEN + 40],Name[33],Part[LOG_LEN + 1],Players[MAX_PLAYERS],Num,To[MAX_PLAYERS],Count
	new Float:Range = cvar_exists("h9_tts_npc_range") ? get_cvar_float("h9_tts_npc_range") : 500.0
	get_players(Players,Num,"ach")
	for(new p;p < Num;p++)
	{
		new Float:Dist = entity_range(Players[p],Ent)
		if(Dist < Range && (Dist < Range * 0.5 || fm_visible(Players[p],Ent)))
			To[Count++] = Players[p]
	}
	if(!Count)
		return

	entity_get_string(Ent,EV_SZ_noise1,Name,32)
	formatex(Full,charsmax(Full),"%s: %s",Name,Text)
	replace_all(Full,charsmax(Full),"^"","'")
	new bool:Log = bool:cvar_exists("msscript_mutants"),At,Len = strlen(Full)
	while(At < Len)
	{
		new End = min(LOG_LEN,Len - At)
		if(At + End < Len)
		{
			new Cut = End
			while(Cut > LOG_LEN / 2 && Full[At + Cut] != ' ')
				Cut--
			if(Full[At + Cut] == ' ')
				End = Cut
		}
		copy(Part,End,Full[At])
		At += End
		while(At < Len && Full[At] == ' ')
			At++
		for(new p;p < Count;p++)
		{
			if(Log)
				server_cmd("msscript_log %d %d ^"%s^"",To[p],LOG_KIND,Part)
			else
				client_print(To[p],print_chat,"%s",Part)
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------- when

public EventUse(Name[],Data[],Len)
{
	new id = Data[0],Ent = Data[1],Float:Now = get_gametime()
	if(!get_pcvar_num(p_On) || !is_user_connected(id) || !is_valid_ent(Ent))
		return PLUGIN_CONTINUE

	new bool:Again = g_Met[id] == Ent && Now - g_MetAt[id] < GREET_AGAIN
	g_With[id] = Ent
	g_WithAt[id] = Now
	if(!Again && npc_turn(Ent,W_GREET))
	{
		g_Met[id] = Ent
		g_MetAt[id] = Now
	}
	return PLUGIN_CONTINUE
}

public EventTells(Name[],Data[],Len)
{
	new id = Data[0],Ent = Data[1],Word = Data[2]
	if(!get_pcvar_num(p_On) || Word < 0 || Word >= W_COUNT || !is_user_connected(id) || !is_valid_ent(Ent))
		return PLUGIN_CONTINUE

	g_With[id] = Ent
	g_WithAt[id] = get_gametime()
	// one who buys ten of a thing is thanked once in a while, not ten times
	new n = npc_index(Ent)
	if(n >= 0 && get_gametime() - g_Spoke[n] >= 2.5)
		npc_turn(Ent,Word)
	return PLUGIN_CONTINUE
}

public EventRob(Name[],Data[],Len)
{
	new id = Data[0]
	if(get_pcvar_num(p_On) && is_user_connected(id) && g_With[id] && is_valid_ent(g_With[id]) && entity_range(id,g_With[id]) < BYE_DIST)
	{
		npc_turn(g_With[id],W_ROB)
		g_With[id] = 0
	}
	return PLUGIN_CONTINUE
}

public Tick()
{
	if(!get_pcvar_num(p_On))
		return

	new Float:Now = get_gametime(),Players[MAX_PLAYERS],Num
	get_players(Players,Num,"ach")
	for(new p;p < Num;p++)
	{
		new id = Players[p],Ent = g_With[id]
		if(!Ent)
			continue
		if(!is_valid_ent(Ent) || Now - g_WithAt[id] > BYE_LATE)
			g_With[id] = 0
		else if(entity_range(id,Ent) > BYE_DIST)
		{
			g_With[id] = 0
			if(entity_range(id,Ent) < BYE_DIST * 2.5)
				npc_turn(Ent,W_BYE)
		}
	}

	if(Now >= g_LookAt)
		npcs_look()
	new Float:Every = get_pcvar_float(p_Idle)
	if(Every <= 0.0 || !Num || Now - g_LastIdle < IDLE_APART)
		return
	new From = g_Npcs ? random(g_Npcs) : 0
	for(new i;i < g_Npcs;i++)
	{
		new n = (From + i) % g_Npcs
		if(Now < g_NextIdle[n] || Now - g_Spoke[n] < IDLE_QUIET || !is_valid_ent(g_Npc[n]))
			continue
		new bool:Near
		for(new p;p < Num && !Near;p++)
			Near = entity_range(Players[p],g_Npc[n]) < IDLE_DIST && fm_visible(Players[p],g_Npc[n])
		if(!Near)
			continue
		g_NextIdle[n] = Now + Every * random_float(0.6,1.4)
		if(npc_turn(g_Npc[n],W_IDLE))
		{
			g_LastIdle = Now
			return
		}
	}
}

bool:fm_visible(id,Ent)
{
	new Float:From[3],Float:Off[3],Float:To[3],Float:Open
	pev(id,pev_origin,From)
	pev(id,pev_view_ofs,Off)
	pev(Ent,pev_origin,To)
	for(new i;i < 3;i++)
		From[i] += Off[i]
	engfunc(EngFunc_TraceLine,From,To,IGNORE_MONSTERS,id,0)
	get_tr2(0,TR_flFraction,Open)
	return Open >= 1.0 || get_tr2(0,TR_pHit) == Ent
}

// ---------------------------------------------------------------------------------------------------------------------- the console

public CmdReload()
{
	if(g_Text)
		lines_read()
	return PLUGIN_HANDLED
}

public CmdSay()
{
	new Arg[12],Word[12]
	read_argv(1,Arg,11)
	read_argv(2,Word,11)
	new Ent = str_to_num(Arg),w = word_of(Word)
	if(!g_Text || w < 0 || !is_valid_ent(Ent))
		server_print("arp_h9_npcvoice_say <npc entity> <greet|sale|poor|buy|heal|join|leave|full|bye|rob|idle>")
	else
		server_print("%s",npc_say(Ent,w) ? "said" : "nothing said: it is no NPC or has no such line")
	return PLUGIN_HANDLED
}

public CmdShow()
{
	if(!g_Text)
		return PLUGIN_HANDLED
	npcs_look()
	server_print("NPC voices: arp_h9_npcvoice %d, %d lines in %d sections, %d NPCs",get_pcvar_num(p_On),g_Lines,g_Sects,g_Npcs)
	for(new n;n < g_Npcs;n++)
	{
		new Name[33],Trade[32],Sects[8],Count = npc_sections(g_Npc[n],Sects,8),Num[W_COUNT],Text[128],Voice[24]
		entity_get_string(g_Npc[n],EV_SZ_noise1,Name,32)
		npc_trade(g_Npc[n],Trade,31)
		for(new s;s < Count;s++)
		{
			for(new l;l < g_Lines;l++)
				if(g_LineSect[l] == Sects[s])
					Num[g_LineWord[l]]++
			if(!Voice[0])
				copy(Voice,23,g_SectVoice[Sects[s]])
		}
		for(new w;w < W_COUNT;w++)
			if(Num[w])
				format(Text,127,"%s %s %d",Text,g_Words[w],Num[w])
		server_print("  #%d %s (%s) voice %s:%s",g_Npc[n],Name,Trade,Voice[0] ? Voice : "by its model",Text[0] ? Text : " silent")
	}
	return PLUGIN_HANDLED
}
