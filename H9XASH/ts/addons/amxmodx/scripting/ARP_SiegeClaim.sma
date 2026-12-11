#include <amxmodx>
#include <engine>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Siege>
#include <h9_vgui>

// H9: ARP_SiegeClaim -- the claim console of each town of a map's sieges: the spot a player holds the use key on for arp_h9_claim_secs seconds, under an orange bar, to claim a town in siege for
// his faction (docs\ARP_SIEGE.txt). ARP_Siege keeps the sieges and decides the claim; this plugin makes the consoles, runs the hold and asks ARP_Siege through the natives of
// include\ApolloRP_H9Siege.inc.
//
// A CONSOLE is three entities at the spot of the `claim` line of a [town] section of the map's siege.ini (claim "<x y z>" <angle> "<name>": a standing origin, floor + 36, the way its front
// looks, its name), made while arp_h9_claim is on and removed, every one of them, within a second of arp_h9_claim 0. THE BODY is an ARP NPC (ARP_RegisterNpc) with the invisible model of the
// bank terminals: the core makes it SOLID_NOT and reaches it, as it reaches those terminals, when a player presses the use key within 100 units of it and in sight; the core then calls
// ClaimUse here, and its plaque shows the name. THE PROP stands on the floor at the same spot, turned to the angle: the Uplink mode's device (models\tsm_uplink.mdl, whose origin is its
// base), not solid, under a glow shell. THE RING lies flat 2 units over the floor: sprites\h9_claim_ring.spr, additive, scaled to a radius of 96 units. A town with no `claim` line has
// no console.
//
// TWO LOOKS of the same entities, set at once by the forward ARP_H9_SiegeChanged and checked again every second (ARP_H9_SiegeOn): the town is in siege, the device shows under an orange
// shell (255 140 0) and the ring shows (renderamt 255; it plays its own frames on the player's clock, which costs no traffic); it is not, the device and the ring are hidden (rendermode
// kRenderTransTexture with renderamt 0, and renderamt 0: never an effects flag, which reaches the client in 8 bits). Nothing is made or removed when a town goes in or out of siege; the
// body stays, invisible as always, and a press on it while its town is not in siege gets no answer at all.
//
// THE HOLD. A press on the body of a town in siege asks ARP_H9_SiegeMayClaim; a refusal is one [ARP] line to the player and no hold. A player who is
// cuffed or jailed (ARP_JailMod's H9_Restrained) is refused too. Else a task looks every tenth of a second, and the hold goes on while ALL of these hold: arp_h9_claim is on, the town
// is in siege, the player is alive and keeps the use key down, is not restrained, stands within 100 units of the body and sees it (the core's own test for the terminals), and his team
// (ARP_H9_TeamOf) is the one he pressed with. Anything else ends it ("Claim interrupted.", or "Claim interrupted: the siege of <Town> is over."; nothing for one who left or for
// arp_h9_claim 0), and the next press starts again from nothing. A hit does not end it. The progress is the seconds held over arp_h9_claim_secs (read at the press, 5 to 600), shown
// to the player alone with h9vgui_notice_bar in the slot "siege.claim" ("CLAIMING <TOWN>", orange, refreshed each tick). When it passes a quarter, a half and three quarters, the
// players of the faction that holds the town and every player within 600 units of the console read one line each ("The console of <Town> is being claimed (50 per cent)."), with no
// name. When it is full the hold ends and ARP_H9_SiegeClaim is called once: ARP_Siege writes the claim, ends the siege and tells everyone, or tells the player why not. Two players may
// hold at once: the first to finish claims, the other is refused by ARP_Siege or stopped at his next tick by the end of the siege. Bots press nothing.
//
// arp_h9_claim 0 (the default) is stock Apollo RP: no entity, no hold, no task but the once-a-second look at the cvar. Without ARP_Siege the plugin says so once in the log and idles.

#define CL_TOWNS       8        // consoles of one siege.ini
#define CL_KEY         8        // a town's key: 7 characters and the end, as ARP_Siege keeps it
#define CL_NAME        33       // a console's name: 32 characters, the most an NPC's name holds
#define CL_LINE        256      // a line of siege.ini is read this many characters at a time
#define CL_POLL        1.0      // seconds between the looks at the cvar and at each town's siege
#define CL_TICK        0.1      // seconds between two looks at a hold
#define CL_TASK_POLL   7821
#define CL_TASK_HOLD   7830     // + the player's index
#define CL_REACH       100      // the core reaches a terminal from this far (units, origin to origin)
#define CL_TELL        600      // the progress lines reach the players this near the console
#define CL_STAND       36.0     // a standing origin is this far above the floor
#define CL_RING_UP     2.0      // the ring lies this far above the floor
#define CL_RING_R      96.0     // the ring's radius on the floor (units)
#define CL_RING_PX     56.0     // the ring's radius in the sprite (pixels)
#define CL_SECS_MIN    5.0
#define CL_SECS_MAX    600.0

// why a hold ends
#define CL_END_OFF     1        // arp_h9_claim 0: nothing said
#define CL_END_GONE    2        // the player left or the console is gone: nothing said
#define CL_END_SIEGE   3        // the town is no longer in siege
#define CL_END_DEAD    4
#define CL_END_LETGO   5
#define CL_END_CUFFED  6
#define CL_END_AWAY    7        // too far from the body, or a wall between
#define CL_END_TEAM    8
#define CL_END_FULL    9        // the bar is full: the claim is asked for

new const g_EndWord[][] = {"", "arp_h9_claim 0", "gone", "the siege is over", "died", "let go", "restrained", "out of reach", "changed team", "full"}

new g_BodyModel[] = "models/player/Invisible/invisible.mdl"
new g_PropModel[] = "models/tsm_uplink.mdl"
new g_RingModel[] = "sprites/h9_claim_ring.spr"
new g_Handler[] = "ClaimUse"
new g_NoProperty[] = ""
new g_PropClass[] = "h9_claim_console"
new g_RingClass[] = "h9_claim_ring"

new p_Claim                                     // arp_h9_claim: the consoles stand
new p_Secs                                      // arp_h9_claim_secs: the seconds of a hold

// the consoles of siege.ini, in its order
new g_Cons
new g_CKey[CL_TOWNS][CL_KEY]
new Float:g_COrigin[CL_TOWNS][3]
new Float:g_CAngle[CL_TOWNS]
new g_CName[CL_TOWNS][CL_NAME]

// their entities while they stand, and the look each has (-1 none yet, 0 grey, 1 orange)
new g_Built
new g_Body[CL_TOWNS]
new g_Prop[CL_TOWNS]
new g_Ring[CL_TOWNS]
new g_Look[CL_TOWNS]

// each player's hold: the console (-1 none), when it began, how long it must last, his team at the press, the progress lines already given (bits 1 to 3)
new g_HoldCon[MAX_PLAYERS + 1] = {-1, ...}
new Float:g_HoldStart[MAX_PLAYERS + 1]
new Float:g_HoldSecs[MAX_PLAYERS + 1]
new g_HoldTeam[MAX_PLAYERS + 1]
new g_HoldMarks[MAX_PLAYERS + 1]

new g_BodyOk                                    // the three files are there and precached
new g_PropOk
new g_RingOk
new g_Ready                                     // siege.ini has been read
new g_NoSiege                                   // ARP_Siege is not loaded
new g_NoSiegeSaid

// ---------------------------------------------------------------------------------------------------------------------- start

public plugin_natives()
	set_native_filter("claim_NativeFilter")

// The plugin loads without ARP_Siege: a native of it that is not there is noted when the plugin loads, and answers 0 when it is called. Without ARP_Siege the plugin says so once
// in the log, precaches nothing and makes nothing.
public claim_NativeFilter(const name[],index,trap)
{
	#pragma unused index

	if(equal(name,"ARP_H9_Siege",12) || equal(name,"ARP_H9_Town",11))
	{
		g_NoSiege = 1

		if(trap)
			claim_say_nosiege()

		return PLUGIN_HANDLED
	}

	return trap ? PLUGIN_CONTINUE : PLUGIN_HANDLED
}

claim_say_nosiege()
{
	if(g_NoSiegeSaid)
		return

	g_NoSiegeSaid = 1
	log_amx("[SIEGE] ARP_Siege is not loaded: ARP_SiegeClaim idles")
}

public plugin_precache()
{
	h9vgui_precache()

	if(g_NoSiege)
		return

	g_BodyOk = claim_precache(g_BodyModel,"no console is made")
	g_PropOk = claim_precache(g_PropModel,"the consoles stand without their prop")
	g_RingOk = claim_precache(g_RingModel,"the consoles stand without their ring")
}

// a file of the consoles, precached when it is there; a missing one is said in the log
claim_precache(const file[],const without[])
{
	if(!file_exists(file))
	{
		log_amx("[SIEGE] %s is missing: %s",file,without)

		return 0
	}

	precache_model(file)

	return 1
}

public plugin_init()
{
	h9vgui_init("siegeclaim")

	// arp_h9_claim 1: the claim console of each town of siege.ini stands (0 is stock Apollo RP: none); arp_h9_claim_secs: the seconds a player holds the use key on it to claim the town
	// (5 to 600, read when a hold begins)
	p_Claim = register_cvar("arp_h9_claim","0")
	p_Secs = register_cvar("arp_h9_claim_secs","30")

	set_task(CL_POLL,"ClaimPoll",CL_TASK_POLL,_,_,"b")
}

// The core runs this from its plugin_precache, before this plugin's plugin_init: the cvars are not there yet, so the consoles are made by the first look at them (ClaimPoll).
public ARP_Init()
{
	ARP_RegisterPlugin("SiegeClaim",ARP_VERSION,"H9","The claim console of each town in siege: hold the use key on it to claim the town for your faction")

	if(g_NoSiege)
	{
		claim_say_nosiege()

		return
	}

	claim_ini_read()

	g_Ready = 1
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	claim_clear()
	remove_task(CL_TASK_POLL)

	pause("d")
}

public client_disconnected(id)
{
	if(id >= 1 && id <= MAX_PLAYERS && g_HoldCon[id] >= 0)
		claim_hold_end(id,CL_END_GONE)
}

// ---------------------------------------------------------------------------------------------------------------------- siege.ini

stock bool:claim_is_num(const s[])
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

// the `claim` lines of the [town] sections; every other section and key is another plugin's and is left alone
claim_ini_read()
{
	new File = ARP_FileOpen("siege.ini","r")
	if(!File)
	{
		log_amx("[SIEGE] siege.ini: no file for this map, so ARP_SiegeClaim has no console")

		return
	}

	new Line[CL_LINE],Key[32],V1[64],V2[16],V3[64],Kind[16],SectKey[16],Town[CL_KEY],X[16],Y[16],Z[16]
	new Num,Len,LineNo,c,bool:InTown

	while(!feof(File))
	{
		Line[0] = 0
		fgets(File,Line,CL_LINE - 1)
		Len = strlen(Line)
		LineNo++

		// a line longer than that is ignored (fgets keeps the start of a line and drops the rest of it, so the next read is the next line): a comment whatever its length and
		// without a word, any other line with one log line
		if(Len >= CL_LINE - 2 && Line[Len - 1] != '^n')
		{
			for(c = 0;Line[c] == ' ' || Line[c] == '^t';)
				c++

			if(Line[c] != ';')
				log_amx("[SIEGE] siege.ini: line %d is longer than %d characters and is ignored",LineNo,CL_LINE - 2)

			continue
		}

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

			if(equali(Kind,"town") && SectKey[0] && strlen(SectKey) < CL_KEY)
			{
				InTown = true
				copy(Town,CL_KEY - 1,SectKey)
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

		if(!equali(Key,"claim"))
			continue

		if(Num < 3 || !V3[0])
		{
			log_amx("[SIEGE] siege.ini: line %d, the claim of [town %s] needs a ^"x y z^", an angle and a name: ignored",LineNo,Town)
			continue
		}

		X[0] = 0
		Y[0] = 0
		Z[0] = 0
		if(parse(V1,X,15,Y,15,Z,15) != 3 || !claim_is_num(X) || !claim_is_num(Y) || !claim_is_num(Z) || !claim_is_num(V2))
		{
			log_amx("[SIEGE] siege.ini: line %d, the claim of [town %s] has a spot or an angle that is not a number: ignored",LineNo,Town)
			continue
		}

		for(c = 0;c < g_Cons;c++)
			if(equali(g_CKey[c],Town))
				break

		if(c < g_Cons)
		{
			log_amx("[SIEGE] siege.ini: line %d, [town %s] has a claim already: ignored",LineNo,Town)
			continue
		}

		if(g_Cons >= CL_TOWNS)
		{
			log_amx("[SIEGE] siege.ini: line %d, more than %d claims: ignored",LineNo,CL_TOWNS)
			continue
		}

		if(strlen(V3) > CL_NAME - 1)
			log_amx("[SIEGE] siege.ini: line %d, the console's name is longer than %d characters and is cut",LineNo,CL_NAME - 1)

		copy(g_CKey[g_Cons],CL_KEY - 1,Town)
		g_COrigin[g_Cons][0] = str_to_float(X)
		g_COrigin[g_Cons][1] = str_to_float(Y)
		g_COrigin[g_Cons][2] = str_to_float(Z)
		g_CAngle[g_Cons] = str_to_float(V2)
		copy(g_CName[g_Cons],CL_NAME - 1,V3)

		// no "%" reaches a client: TS's client reads a centre print's text as a printf format
		new i,j

		for(i = 0;g_CName[g_Cons][i];i++)
			if(g_CName[g_Cons][i] != '%')
				g_CName[g_Cons][j++] = g_CName[g_Cons][i]

		g_CName[g_Cons][j] = 0
		g_Cons++
	}

	fclose(File)
}

// ---------------------------------------------------------------------------------------------------------------------- the consoles

// the display name of console c's town (ARP_Siege's; the key when it has none)
claim_town(c,out[],len)
{
	if(!ARP_H9_TownName(g_CKey[c],out,len))
		copy(out,len,g_CKey[c])
}

// an entity id of this plugin, still the entity it made
stock bool:claim_is(ent,const cls[])
{
	if(ent <= 0 || !is_valid_ent(ent))
		return false

	new Have[20]
	entity_get_string(ent,EV_SZ_classname,Have,19)

	return bool:equal(Have,cls)
}

stock bool:claim_is_body(c)
{
	if(!claim_is(g_Body[c],"arp_npc"))
		return false

	new Have[CL_NAME]
	entity_get_string(g_Body[c],EV_SZ_noise1,Have,CL_NAME - 1)

	return bool:equal(Have,g_CName[c])
}

claim_build()
{
	g_Built = 1

	if(!g_BodyOk)
		return

	new made,Float:Floor[3]

	for(new c;c < g_Cons;c++)
	{
		g_Body[c] = ARP_RegisterNpc(g_CName[c],g_COrigin[c],g_CAngle[c],g_BodyModel,g_Handler,0,g_NoProperty)
		g_Prop[c] = 0
		g_Ring[c] = 0
		g_Look[c] = -1

		if(g_Body[c] <= 0 || !is_valid_ent(g_Body[c]))
		{
			g_Body[c] = 0
			log_amx("[SIEGE] the console of %s could not be made",g_CKey[c])

			continue
		}

		// the core has dropped the body to the floor: its origin stands CL_STAND above it
		entity_get_vector(g_Body[c],EV_VEC_origin,Floor)
		Floor[2] -= CL_STAND

		if(g_PropOk)
			g_Prop[c] = claim_make_prop(c,Floor)

		if(g_RingOk)
			g_Ring[c] = claim_make_ring(Floor)

		claim_look(c,ARP_H9_SiegeOn(g_CKey[c]) ? 1 : 0)
		made++
	}

	log_amx("[SIEGE] claim consoles made: %d of %d",made,g_Cons)
}

claim_make_prop(c,const Float:Floor[3])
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
	entity_set_int(Ent,EV_INT_solid,SOLID_NOT)
	entity_set_int(Ent,EV_INT_sequence,0)
	entity_set_float(Ent,EV_FL_framerate,1.0)
	entity_set_float(Ent,EV_FL_animtime,get_gametime())

	return Ent
}

claim_make_ring(const Float:Floor[3])
{
	new Ent = create_entity("info_target")
	if(!Ent)
		return 0

	new Float:At[3]
	At[0] = Floor[0]
	At[1] = Floor[1]
	At[2] = Floor[2] + CL_RING_UP

	entity_set_string(Ent,EV_SZ_classname,g_RingClass)
	entity_set_model(Ent,g_RingModel)
	entity_set_origin(Ent,At)
	// an oriented sprite faces along its angles: a pitch of 90 lays it flat
	entity_set_vector(Ent,EV_VEC_angles,Float:{90.0,0.0,0.0})
	entity_set_int(Ent,EV_INT_movetype,MOVETYPE_NONE)
	entity_set_int(Ent,EV_INT_solid,SOLID_NOT)
	entity_set_int(Ent,EV_INT_rendermode,kRenderTransAdd)
	entity_set_float(Ent,EV_FL_renderamt,0.0)
	entity_set_float(Ent,EV_FL_scale,CL_RING_R / CL_RING_PX)

	return Ent
}

// the look of console c: 1 in siege (the device under an orange shell, the ring shown), 0 not (the device and the ring hidden)
claim_look(c,on)
{
	if(g_Look[c] == on)
		return

	g_Look[c] = on

	if(claim_is(g_Prop[c],g_PropClass))
	{
		if(on)
			set_rendering(g_Prop[c],kRenderFxGlowShell,255,140,0,kRenderNormal,16)
		else
			set_rendering(g_Prop[c],kRenderFxNone,0,0,0,kRenderTransTexture,0)
	}

	if(claim_is(g_Ring[c],g_RingClass))
		entity_set_float(g_Ring[c],EV_FL_renderamt,on ? 255.0 : 0.0)
}

// every hold ends and every entity of the consoles goes
claim_clear()
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_HoldCon[id] >= 0)
			claim_hold_end(id,CL_END_OFF)

	new had = g_Built

	for(new c;c < g_Cons;c++)
	{
		if(claim_is_body(c))
			remove_entity(g_Body[c])

		if(claim_is(g_Prop[c],g_PropClass))
			remove_entity(g_Prop[c])

		if(claim_is(g_Ring[c],g_RingClass))
			remove_entity(g_Ring[c])

		g_Body[c] = 0
		g_Prop[c] = 0
		g_Ring[c] = 0
		g_Look[c] = -1
	}

	g_Built = 0

	if(had)
		log_amx("[SIEGE] claim consoles removed (arp_h9_claim 0)")
}

// once a second: the switch, then each town's siege (the forward has usually set it already)
public ClaimPoll()
{
	if(g_NoSiege || !g_Ready)
		return

	if(!get_pcvar_num(p_Claim))
	{
		if(g_Built)
			claim_clear()

		return
	}

	if(!g_Built)
		claim_build()

	for(new c;c < g_Cons;c++)
		if(g_Body[c])
			claim_look(c,ARP_H9_SiegeOn(g_CKey[c]) ? 1 : 0)
}

// ARP_Siege: a town entered or left siege. The console's look follows at once; a town that left ends every hold on its console.
public ARP_H9_SiegeChanged(const town[],on,const why[])
{
	#pragma unused why

	for(new c;c < g_Cons;c++)
	{
		if(!equali(g_CKey[c],town))
			continue

		if(g_Built && g_Body[c])
			claim_look(c,on ? 1 : 0)

		if(on)
			continue

		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(g_HoldCon[id] == c)
				claim_hold_end(id,CL_END_SIEGE)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the hold

// whether the player is cuffed or in jail (ARP_JailMod answers, as its HUD decides it); no JailMod, no one
stock claim_restrained(id)
{
	if(callfunc_begin("H9_Restrained","ARP_JailMod.amxx") != 1)
		return 0

	callfunc_push_int(id)

	return callfunc_end()
}

// whether the player sees the entity: ARP_Core's own test for its terminals (fm_is_ent_visible): for one that is not solid, nothing between his eyes and its origin
stock bool:claim_visible(index,entity)
{
	new Float:origin[3],Float:view_ofs[3],Float:eyespos[3],Float:entpos[3],Float:fraction

	pev(index,pev_origin,origin)
	pev(index,pev_view_ofs,view_ofs)
	eyespos[0] = origin[0] + view_ofs[0]
	eyespos[1] = origin[1] + view_ofs[1]
	eyespos[2] = origin[2] + view_ofs[2]

	pev(entity,pev_origin,entpos)
	engfunc(EngFunc_TraceLine,eyespos,entpos,0,index)

	switch(pev(entity,pev_solid))
	{
		case SOLID_BBOX..SOLID_BSP:
			return bool:(global_get(glb_trace_ent) == entity)
	}

	global_get(glb_trace_fraction,fraction)

	return fraction == 1.0
}

// the core runs this when a player presses the use key on a console's body
public ClaimUse(id,ent)
{
	if(g_NoSiege || !g_Built || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return

	new c
	for(c = 0;c < g_Cons;c++)
		if(g_Body[c] == ent)
			break

	if(c >= g_Cons || !claim_is_body(c))
		return

	// a console that is not shown (its town is not in siege) answers nothing
	if(!ARP_H9_SiegeOn(g_CKey[c]))
		return

	new Why[96],Town[CL_NAME]

	if(!ARP_H9_SiegeMayClaim(id,g_CKey[c],Why,charsmax(Why)))
	{
		if(!Why[0])
		{
			claim_town(c,Town,charsmax(Town))
			formatex(Why,charsmax(Why),"%s cannot be claimed now.",Town)
		}

		client_print(id,print_chat,"[ARP] %s",Why)

		return
	}

	if(claim_restrained(id))
	{
		claim_town(c,Town,charsmax(Town))
		client_print(id,print_chat,"[ARP] You cannot claim %s while you are restrained.",Town)

		return
	}

	new Float:Secs = get_pcvar_float(p_Secs)
	if(Secs < CL_SECS_MIN)
		Secs = CL_SECS_MIN
	else if(Secs > CL_SECS_MAX)
		Secs = CL_SECS_MAX

	remove_task(CL_TASK_HOLD + id)

	g_HoldCon[id] = c
	g_HoldStart[id] = get_gametime()
	g_HoldSecs[id] = Secs
	g_HoldTeam[id] = ARP_H9_TeamOf(id)
	g_HoldMarks[id] = 0

	set_task(CL_TICK,"ClaimTick",CL_TASK_HOLD + id,_,_,"b")

	claim_bar(id,c,0)

	new Name[33]
	get_user_name(id,Name,32)
	claim_town(c,Town,charsmax(Town))
	log_amx("[SIEGE] %s: %s began a claim hold of %.0f s (team %d)",Town,Name,Secs,g_HoldTeam[id])
}

// the bar on the holder's screen: "CLAIMING <TOWN>", orange, permille 0 to 1000
claim_bar(id,c,permille)
{
	new Town[CL_NAME],Text[48]
	claim_town(c,Town,charsmax(Town))
	formatex(Text,charsmax(Text),"CLAIMING %s",Town)
	strtoupper(Text)

	h9vgui_notice_bar(id,"siege.claim",Text,permille,0.25,255,140,0,-1.0,0.47)
}

// a quarter, a half or three quarters of a hold on console c: one line to the players of the faction that holds the town and to every player within CL_TELL units of the console
claim_tell(c,quarter)
{
	new Town[CL_NAME],Holder = ARP_H9_TownHolder(g_CKey[c])
	claim_town(c,Town,charsmax(Town))

	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(!is_user_connected(p))
			continue

		if(ARP_H9_SideOf(p) == Holder || get_entity_distance(p,g_Body[c]) <= CL_TELL)
			client_print(p,print_chat,"[ARP] The console of %s is being claimed (%d per cent).",Town,quarter * 25)
	}
}

public ClaimTick(taskid)
{
	new id = taskid - CL_TASK_HOLD

	if(id < 1 || id > MAX_PLAYERS || g_HoldCon[id] < 0)
	{
		remove_task(taskid)

		return
	}

	new c = g_HoldCon[id],Body = g_Body[c]

	if(!get_pcvar_num(p_Claim) || !g_Built)
		claim_hold_end(id,CL_END_OFF)
	else if(!is_user_connected(id) || !claim_is_body(c))
		claim_hold_end(id,CL_END_GONE)
	else if(!ARP_H9_SiegeOn(g_CKey[c]))
		claim_hold_end(id,CL_END_SIEGE)
	// before the death: a job of another team moves a living player, and TS's move kills him
	else if(ARP_H9_TeamOf(id) != g_HoldTeam[id])
		claim_hold_end(id,CL_END_TEAM)
	else if(!is_user_alive(id))
		claim_hold_end(id,CL_END_DEAD)
	else if(!(entity_get_int(id,EV_INT_button) & IN_USE))
		claim_hold_end(id,CL_END_LETGO)
	else if(claim_restrained(id))
		claim_hold_end(id,CL_END_CUFFED)
	else if(get_entity_distance(id,Body) > CL_REACH || !claim_visible(id,Body))
		claim_hold_end(id,CL_END_AWAY)
	else
	{
		new Float:Held = get_gametime() - g_HoldStart[id]

		if(Held >= g_HoldSecs[id])
		{
			claim_bar(id,c,1000)
			claim_hold_end(id,CL_END_FULL)

			// the hold is over before the claim is asked for: ARP_Siege may end the siege (and so every other hold) before it answers
			new Name[33],Town[CL_NAME]
			get_user_name(id,Name,32)
			claim_town(c,Town,charsmax(Town))
			log_amx("[SIEGE] %s: the claim of %s is %s by ARP_Siege",Town,Name,ARP_H9_SiegeClaim(id,g_CKey[c]) ? "accepted" : "refused")

			return
		}

		new Permille = floatround(Held / g_HoldSecs[id] * 1000.0,floatround_floor)

		for(new q = 1;q <= 3;q++)
		{
			if(Permille >= q * 250 && !(g_HoldMarks[id] & (1<<q)))
			{
				g_HoldMarks[id] |= 1<<q
				claim_tell(c,q)
			}
		}

		claim_bar(id,c,Permille)
	}
}

// a hold ends: the task goes, the player reads why (not when he left, not for arp_h9_claim 0, not when it filled: ARP_Siege speaks then), and the log has a line
claim_hold_end(id,why)
{
	remove_task(CL_TASK_HOLD + id)

	new c = g_HoldCon[id]
	g_HoldCon[id] = -1

	if(c < 0)
		return

	new Town[CL_NAME],Name[33]
	claim_town(c,Town,charsmax(Town))

	if(why == CL_END_SIEGE)
		client_print(id,print_chat,"[ARP] Claim interrupted: the siege of %s is over.",Town)
	else if(why >= CL_END_DEAD && why <= CL_END_TEAM)
		client_print(id,print_chat,"[ARP] Claim interrupted.")

	if(why != CL_END_FULL)
	{
		get_user_name(id,Name,32)
		log_amx("[SIEGE] %s: the claim hold of %s ended after %.1f s: %s",Town,Name,get_gametime() - g_HoldStart[id],g_EndWord[why])
	}
}
